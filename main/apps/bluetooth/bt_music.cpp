#include "bt_music.h"
#include "now_playing.h"
#include "board/audio_out.h"
#include "esp_a2dp_api.h"
#include "esp_avrc_api.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace music {
namespace {
constexpr char tag[] = "music";
std::atomic<State> state{State::Error};
std::atomic<Pairing> pairing{Pairing::Waiting};
std::atomic<bool> output_ok{false}, remote{false};
std::atomic<int> volume{32};
std::atomic<uint32_t> rate{deck_config::initial_rate_hz}, dropped{0}, played{0};
std::atomic<bool> mono{false};
RingbufHandle_t pcm;
std::atomic<bool> closing{false}, pcm_stopped{false}, profile_closed{false};
std::atomic<uint32_t> reconnect_due{0};
std::atomic<bool> retry_connect{false};
bool defer_reconnect;
portMUX_TYPE link_lock = portMUX_INITIALIZER_UNLOCKED;
esp_bd_addr_t peer{};
esp_a2d_connection_state_t link_state = ESP_A2D_CONNECTION_STATE_DISCONNECTED;
portMUX_TYPE sample_lock              = portMUX_INITIALIZER_UNLOCKED;
int16_t recent[fft_size];
uint32_t sample_time;

bool saved_source(esp_bd_addr_t &address)
{
    nvs_handle_t handle;
    if (nvs_open("audio_bt", NVS_READONLY, &handle) != ESP_OK) return false;
    size_t length     = sizeof(address);
    const auto result = nvs_get_blob(handle, "source", address, &length);
    nvs_close(handle);
    return result == ESP_OK && length == sizeof(address);
}

void clear_source(const esp_bd_addr_t address, bool no_bonds)
{
    esp_bd_addr_t saved;
    if (!saved_source(saved) || (!no_bonds && memcmp(saved, address, sizeof(saved)))) return;
    nvs_handle_t handle;
    if (nvs_open("audio_bt", NVS_READWRITE, &handle) != ESP_OK) return;
    if (nvs_erase_key(handle, "source") != ESP_OK || nvs_commit(handle) != ESP_OK)
        ESP_LOGW(tag, "Could not clear audio source");
    nvs_close(handle);
}

// Select from the actual stack records. A stale preference can point to an
// address which ESP-IDF will report as removed even if it was never bonded.
int previous_bond(esp_bd_addr_t &address, bool manual)
{
    esp_bd_addr_t bonds[16];
    int count = 16;
    if (esp_bt_gap_get_bond_device_list(&count, bonds) != ESP_OK) return -1;
    if (!count) return 0;
    esp_bd_addr_t saved;
    if (saved_source(saved)) {
        for (int i = 0; i < count; ++i) {
            if (memcmp(saved, bonds[i], sizeof(saved)) == 0) {
                memcpy(address, bonds[i], sizeof(address));
                return count;
            }
        }
        if (!manual) return 0;
    }
    // Never guess which of several phones to forget.
    if (manual && count != 1) return 0;
    memcpy(address, bonds[0], sizeof(address));
    return count;
}

void enable_pairing(Pairing result)
{
    if (closing || state != State::Pairing || remote) return;
    const auto scan = esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
    pairing         = scan == ESP_OK ? result : Pairing::Failed;
    ESP_LOGI(tag, "Pairing scan %s, bonds=%d", esp_err_to_name(scan), esp_bt_gap_get_bond_device_num());
}

}  // namespace

// Only an explicit key action may remove a bond. An offline phone is normal.
void pair_again()
{
    reconnect_due = 0;
    retry_connect = false;
    if (closing || state != State::Pairing || remote || pairing == Pairing::Connecting || pairing == Pairing::Resetting)
        return;
    esp_bd_addr_t address{};
    const int count = previous_bond(address, true);
    if (count <= 0) {
        enable_pairing(count == 0 ? Pairing::Ready : Pairing::Failed);
        return;
    }
    esp_bt_gap_profile_status_t gap{};
    if (esp_bt_gap_get_profile_status(&gap) != ESP_OK || gap.bredr_acl_link_num) {
        enable_pairing(Pairing::Failed);
        return;
    }
    if (closing || state != State::Pairing || remote || pairing == Pairing::Connecting) return;
    pairing = Pairing::Resetting;
    if (esp_bt_gap_remove_bond_device(address) != ESP_OK) enable_pairing(Pairing::Failed);
}

namespace {
void reconnect_previous()
{
    if (closing || state != State::Pairing || remote || pairing != Pairing::Waiting) return;
    esp_bd_addr_t address;
    const int count = previous_bond(address, false);
    if (count <= 0) {
        enable_pairing(Pairing::Waiting);
        return;
    }
    if (closing || state != State::Pairing || remote || pairing != Pairing::Waiting) return;
    const auto result = esp_a2d_sink_connect(address);
    if (result != ESP_OK) enable_pairing(Pairing::Waiting);
    ESP_LOGI(tag, "Reconnect previous source (%d bonds): %s", count, esp_err_to_name(result));
}

void remember_source(const esp_bd_addr_t address)
{
    nvs_handle_t handle;
    if (nvs_open("audio_bt", NVS_READWRITE, &handle) != ESP_OK) return;
    if (nvs_set_blob(handle, "source", address, sizeof(esp_bd_addr_t)) != ESP_OK || nvs_commit(handle) != ESP_OK)
        ESP_LOGW(tag, "Could not save audio source");
    nvs_close(handle);
}

void on_pcm(const uint8_t *bytes, uint32_t size)
{
    // Bluedroid owns this buffer. Never wait for the LCD or the I2S DMA here.
    if (!closing && size && xRingbufferSend(pcm, bytes, size, 0) != pdTRUE) ++dropped;
}

void playback(void *)
{
    int16_t samples[fft_size * 2];
    int16_t analysis[fft_size];
    int collected = 0;
    int level     = 0;
    for (;;) {
        const int channels       = mono ? 1 : 2;
        const size_t frame_bytes = channels * sizeof(int16_t);
        size_t bytes             = 0;
        auto *data =
            static_cast<int16_t *>(xRingbufferReceiveUpTo(pcm, &bytes, pdMS_TO_TICKS(15), fft_size * frame_bytes));
        if (closing) {
            if (data) vRingbufferReturnItem(pcm, data);
            if (output_ok) audio_out::fade_out();
            pcm_stopped = true;
            vTaskDelete(nullptr);
            return;
        }
        if (!data || state != State::Playing) {
            if (data) vRingbufferReturnItem(pcm, data);
            if (output_ok && audio_out::fade_out() != ESP_OK) ESP_LOGW(tag, "PCM drain failed");
            collected = 0;
            level     = 0;
            continue;
        }
        const int frames = bytes / frame_bytes;
        const int vol    = volume.load();
        const int target = vol * vol * 32768 / 10000;
        for (int i = 0; i < frames; ++i) {
            const int left  = data[i * channels];
            const int right = data[i * channels + channels - 1];
            level += std::clamp(target - level, -64, 64);
            samples[2 * i]        = left * level / 32768;
            samples[2 * i + 1]    = right * level / 32768;
            analysis[collected++] = (left + right) / 2;
            if (collected == fft_size) {
                portENTER_CRITICAL(&sample_lock);
                memcpy(recent, analysis, sizeof(recent));
                sample_time = esp_timer_get_time() / 1000;
                portEXIT_CRITICAL(&sample_lock);
                collected = 0;
            }
        }
        vRingbufferReturnItem(pcm, data);
        if (output_ok) {
            if (audio_out::set_rate(rate.load()) != ESP_OK || audio_out::play(samples, frames) != ESP_OK) {
                output_ok = false;
                ESP_LOGE(tag, "I2S output stopped");
            } else {
                played += frames;
            }
        }
    }
}

void on_a2dp(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *p)
{
    if (event == ESP_A2D_CONNECTION_STATE_EVT) {
        portENTER_CRITICAL(&link_lock);
        link_state = p->conn_stat.state;
        if (link_state == ESP_A2D_CONNECTION_STATE_CONNECTED) memcpy(peer, p->conn_stat.remote_bda, sizeof(peer));
        portEXIT_CRITICAL(&link_lock);
    }
    if (closing) {
        if (event == ESP_A2D_PROF_STATE_EVT && p->a2d_prof_stat.init_state == ESP_A2D_DEINIT_SUCCESS)
            profile_closed = true;
        return;
    }
    switch (event) {
        case ESP_A2D_CONNECTION_STATE_EVT:
            reconnect_due = 0;
            ESP_LOGI(tag, "A2DP connection %d", p->conn_stat.state);
            if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTING) {
                pairing = Pairing::Connecting;
            } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
                retry_connect = false;
                state         = State::Connected;
                pairing       = Pairing::Waiting;
                esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
                remember_source(p->conn_stat.remote_bda);
            } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
                // A transient ACL slot conflict can reject the first outgoing open.
                // Retry once, only before the first successful connection.
                if (pairing == Pairing::Connecting && retry_connect.exchange(false))
                    reconnect_due = uint32_t(esp_timer_get_time() / 1000 + 3000) | 1U;
                state = State::Pairing;
                enable_pairing(Pairing::Waiting);
            }
            break;
        case ESP_A2D_AUDIO_CFG_EVT: {
            const auto &sbc = p->audio_cfg.mcc.cie.sbc_info;
            switch (sbc.samp_freq) {
                case ESP_A2D_SBC_CIE_SF_48K:
                    rate = 48000;
                    break;
                case ESP_A2D_SBC_CIE_SF_32K:
                    rate = 32000;
                    break;
                case ESP_A2D_SBC_CIE_SF_16K:
                    rate = 16000;
                    break;
                default:
                    rate = 44100;
                    break;
            }
            mono = sbc.ch_mode == ESP_A2D_SBC_CIE_CH_MODE_MONO;
            ESP_LOGI(tag, "SBC %u Hz, %d channels", unsigned(rate.load()), mono ? 1 : 2);
            break;
        }
        case ESP_A2D_AUDIO_STATE_EVT:
            if (state != State::Pairing) {
                state = p->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED ? State::Playing : State::Connected;
            }
            ESP_LOGI(tag, "A2DP stream %d", p->audio_stat.state);
            break;
        case ESP_A2D_PROF_STATE_EVT:
            ESP_LOGI(tag, "A2DP profile state %d", p->a2d_prof_stat.init_state);
            if (p->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS) {
                // Cold boot reconnects immediately. After local playback allow a quick
                // exit before asking Bluedroid to start a non-cancellable connection.
                if (defer_reconnect)
                    reconnect_due = uint32_t(esp_timer_get_time() / 1000 + 2200) | 1U;
                else
                    reconnect_previous();
            }
            break;
        default:
            break;
    }
}

void on_avrc(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *p)
{
    if (event == ESP_AVRC_CT_CONNECTION_STATE_EVT) {
        remote = p->conn_stat.connected;
        if (!remote && state == State::Pairing) enable_pairing(Pairing::Waiting);
        ESP_LOGI(tag, "AVRCP %s", remote ? "ready" : "offline");
    }
    now_playing::event(event, *p);
}

void on_gap(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p)
{
    if (event == ESP_BT_GAP_AUTH_CMPL_EVT) {
        ESP_LOGI(tag, "pairing status %d", p->auth_cmpl.stat);
        if (p->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS) enable_pairing(Pairing::Failed);
    } else if (event == ESP_BT_GAP_REMOVE_BOND_DEV_COMPLETE_EVT) {
        const auto &removed = p->remove_bond_dev_cmpl;
        ESP_LOGI(tag, "Remove previous bond status=%d", removed.status);
        esp_bd_addr_t bonds[16];
        int count = 16;
        bool success =
            removed.status == ESP_BT_STATUS_SUCCESS && esp_bt_gap_get_bond_device_list(&count, bonds) == ESP_OK;
        for (int i = 0; success && i < count; ++i)
            if (!memcmp(removed.bda, bonds[i], sizeof(removed.bda))) success = false;
        if (success) clear_source(removed.bda, count == 0);
        enable_pairing(success ? Pairing::Ready : Pairing::Failed);
    } else if (event == ESP_BT_GAP_CFM_REQ_EVT) {
        esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true);
    }
}

bool released_ble;
esp_err_t start_bt()
{
    ESP_RETURN_ON_ERROR(nvs_flash_init(), tag, "NVS");
    if (!released_ble) {
        ESP_RETURN_ON_ERROR(esp_bt_controller_mem_release(ESP_BT_MODE_BLE), tag, "release BLE");
        released_ble = true;
    }
    esp_bt_controller_config_t controller = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_bt_controller_init(&controller), tag, "controller");
    ESP_RETURN_ON_ERROR(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT), tag, "classic");
    esp_bluedroid_config_t host = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_bluedroid_init_with_cfg(&host), tag, "Bluedroid");
    ESP_RETURN_ON_ERROR(esp_bluedroid_enable(), tag, "enable");
    ESP_RETURN_ON_ERROR(esp_bt_gap_register_callback(on_gap), tag, "GAP");
    esp_bt_io_cap_t cap = ESP_BT_IO_CAP_NONE;
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &cap, sizeof(cap)), tag, "SSP");
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_device_name(device_name), tag, "device name");
    esp_bt_cod_t cod{};
    cod.major   = ESP_BT_COD_MAJOR_DEV_AV;
    cod.minor   = 5;  // Loudspeaker
    cod.service = ESP_BT_COD_SRVC_AUDIO | ESP_BT_COD_SRVC_RENDERING;
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_cod(cod, ESP_BT_SET_COD_ALL), tag, "device class");
    ESP_RETURN_ON_ERROR(esp_avrc_ct_init(), tag, "AVRCP");
    ESP_RETURN_ON_ERROR(esp_avrc_ct_register_callback(on_avrc), tag, "AVRCP callback");
    ESP_RETURN_ON_ERROR(esp_a2d_register_callback(on_a2dp), tag, "A2DP callback");
    pairing = Pairing::Waiting;
    state   = State::Pairing;
    ESP_RETURN_ON_ERROR(esp_a2d_sink_init(), tag, "A2DP sink");
    ESP_RETURN_ON_ERROR(esp_a2d_sink_register_data_callback(on_pcm), tag, "PCM");
    return esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
}
}  // namespace

void release_ble()
{
    if (!released_ble && esp_bt_controller_mem_release(ESP_BT_MODE_BLE) == ESP_OK) released_ble = true;
}

void service_reconnect(uint32_t now)
{
    auto due = reconnect_due.load();
    if (due && int32_t(now - due) >= 0 && reconnect_due.compare_exchange_strong(due, 0)) reconnect_previous();
}

void init(bool output_ready, bool resume)
{
    retry_connect   = true;
    defer_reconnect = resume;
    reconnect_due   = 0;
    closing         = false;
    profile_closed  = false;
    pcm_stopped     = false;
    link_state      = ESP_A2D_CONNECTION_STATE_DISCONNECTED;
    rate            = deck_config::initial_rate_hz;
    mono            = false;
    output_ok       = output_ready;
    pcm             = xRingbufferCreate(12288, RINGBUF_TYPE_BYTEBUF);
    if (!pcm || xTaskCreatePinnedToCore(playback, "pcm", 4096, nullptr, 9, nullptr, 1) != pdPASS) {
        ESP_LOGE(tag, "PCM allocation failed");
        return;
    }
    esp_err_t result = start_bt();
    if (result != ESP_OK) {
        state = State::Error;
        ESP_LOGE(tag, "Bluetooth failed: %s", esp_err_to_name(result));
        return;
    }
    ESP_LOGI(tag, "%s discoverable, output=%s", device_name, output_ok ? "ES8388" : "unavailable");
}

// Keep Classic BT memory reserved so a subsequent controller init is legal.
bool shutdown()
{
    if (state == State::Error || !output_ok) return false;
    closing       = true;
    reconnect_due = 0;
    esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
    // Bluedroid ignores DISCONNECT in OPENING. Keep callbacks installed until
    // the connection completes or times out, then detach the active peer once.
    bool disconnect_sent = false;
    const auto deadline  = esp_timer_get_time() + 6500000;
    for (;;) {
        esp_bd_addr_t address;
        portENTER_CRITICAL(&link_lock);
        const auto current = link_state;
        memcpy(address, peer, sizeof(address));
        portEXIT_CRITICAL(&link_lock);
        if (current == ESP_A2D_CONNECTION_STATE_DISCONNECTED && (!disconnect_sent || !remote)) break;
        if (esp_timer_get_time() >= deadline) {
            ESP_LOGW(tag, "A2DP detach timeout, state=%d", int(current));
            return false;
        }
        if (current == ESP_A2D_CONNECTION_STATE_CONNECTED && !disconnect_sent) {
            if (esp_a2d_sink_disconnect(address) != ESP_OK) return false;
            disconnect_sent = true;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (esp_avrc_ct_deinit() != ESP_OK) return false;
    if (esp_a2d_sink_deinit() != ESP_OK) return false;
    for (int i = 0; i < 500 && (!profile_closed || !pcm_stopped); ++i) vTaskDelay(pdMS_TO_TICKS(5));
    if (!profile_closed || !pcm_stopped) {
        ESP_LOGW(tag, "Shutdown timeout: profile=%d PCM=%d", int(profile_closed.load()), int(pcm_stopped.load()));
        return false;
    }
    if (esp_bluedroid_disable() != ESP_OK || esp_bluedroid_deinit() != ESP_OK ||
        esp_bt_controller_disable() != ESP_OK || esp_bt_controller_deinit() != ESP_OK)
        return false;
    vRingbufferDelete(pcm);
    pcm       = nullptr;
    state     = State::Error;
    remote    = false;
    output_ok = false;
    return true;
}

Status status()
{
    auto display         = state.load();
    const bool available = remote.load();
    if (available && (display == State::Playing || display == State::Connected)) {
        display = now_playing::playing(display == State::Playing) ? State::Playing : State::Connected;
    }
    return {display, output_ok.load(), available, pairing.load(), volume.load(), rate.load()};
}

void control(int button, bool held)
{
    if (button != 1 && !held) {
        volume = std::clamp(volume.load() + (button - 1) * 4, 0, 100);
        return;
    }
    if (!remote) return;
    // Labels 0..7 belong to the metadata and notification transactions.
    static uint8_t label  = 0;
    const uint8_t press   = 8 + (label++ & 7);
    const uint8_t release = 8 + (label++ & 7);
    uint8_t command       = button == 0 ? ESP_AVRC_PT_CMD_BACKWARD : ESP_AVRC_PT_CMD_FORWARD;
    if (button == 1) {
        const bool play = status().state != State::Playing;
        command         = play ? ESP_AVRC_PT_CMD_PLAY : ESP_AVRC_PT_CMD_PAUSE;
        now_playing::request_playback(play, press);
    }
    if (esp_avrc_ct_send_passthrough_cmd(press, command, ESP_AVRC_PT_CMD_STATE_PRESSED) != ESP_OK) {
        if (button == 1) now_playing::cancel_playback(press);
        return;
    }
    esp_avrc_ct_send_passthrough_cmd(release, command, ESP_AVRC_PT_CMD_STATE_RELEASED);
}

void report()
{
    if (state == State::Playing) {
        ESP_LOGD(tag, "I2S frames=%u, dropped PCM blocks=%u", unsigned(played.load()), unsigned(dropped.load()));
    }
}

// Compute on the UI task. The audio task only snapshots incoming samples.
void spectrum(uint8_t (&levels)[32])
{
    int16_t input[fft_size];
    portENTER_CRITICAL(&sample_lock);
    memcpy(input, recent, sizeof(input));
    const uint32_t stamp = sample_time;
    portEXIT_CRITICAL(&sample_lock);
    if (uint32_t(esp_timer_get_time() / 1000) - stamp > 150) {
        memset(levels, 0, sizeof(levels));
        return;
    }
    fft(input, levels);
}

}  // namespace music
