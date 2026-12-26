#include "audio/signal.h"
#include "local_audio.h"
#include "board/audio_out.h"
#include "apps/bluetooth/bt_music.h"
#include "apps/bluetooth/now_playing.h"
#include "esp_timer.h"
#include "media/media.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace local {
using namespace deck;
namespace {
// Only a deliberate warm reboot transfers a page between the two radio profiles.
RTC_NOINIT_ATTR uint32_t next_page;
constexpr uint32_t cookie = 0x4d350000;
using audio_out::Input;
struct Command {
    Page page;
    int key;
    bool held;
    Input source = Input::Count;
    bool volume  = false;
};
Input selected = Input::LineIn;
int discard_frames;
QueueHandle_t commands, snapshots;
Status s;
uint64_t total;
float phase;
// Allocate stereo blocks after Bluetooth releases its buffers.
std::unique_ptr<int16_t[]> stereo;
int16_t *samples, *capture;
float quadrature[2][2];

void message(const char *str)
{
    snprintf(s.message, sizeof(s.message), "%s", str);
    ESP_LOGD("local", "page=%d %s", int(s.page), s.message);
}

void stop(const char *reason)
{
    audio_out::fade_out();
    s.active = false;
    if (s.recording) {
        if (!media::finish(true)) reason = "TF write failed";
        s.recording = s.confirm = false;
    }
    media::close();
    message(reason);
}

void apply_source(Input desired)
{
    if (!uses_mic(s.page) || s.confirm || (s.page == Recorder && s.recording && s.active)) return;
    if (s.page == Spectrum) s.active = false;
    if (audio_out::route(desired) == ESP_OK) {
        selected       = desired;
        s.source_error = false;
    } else {
        s.source_error = true;
        if (audio_out::route(selected) != ESP_OK) {
            selected = Input::LineIn;
            audio_out::route(selected);
            s.active = false;
        }
    }
    s.source = selected;
    std::fill_n(s.signal, frames, 0);
    s.peaks[0] = s.peaks[1] = 0;
    // Flush the 64 ms RX DMA backlog and let mic bias settle before monitoring.
    discard_frames = 4800;
}

bool tx_only;
bool radio_retry_available;

void tune_station(int step)
{
    media::close();
    s.active = false;
    s.active = media::station(s, step, [] {
        message("Connecting...");
        xQueueOverwrite(snapshots, &s);
    });
}

void enter(Page page)
{
    if (uses_mic(s.page)) audio_out::route(Input::LineIn);
    stop("Idle");
    if (s.page == Radio && page != Radio) media::leave_radio();
    int volume = s.volume;
    s          = Status{};
    s.volume   = volume;
    s.page     = page;
    total      = 0;
    phase      = 0;
    if (page == Count) return;
    // Free the capture DMA buffers while streaming over Wi-Fi.
    const bool playback = page == Radio || page == Player;
    if (tx_only != playback) {
        if (audio_out::init(!playback) != ESP_OK) {
            message("Codec error");
            s.page = Count;
            return;
        }
        tx_only = playback;
    }
    if (audio_out::set_rate(deck_config::capture_rate_hz) != ESP_OK ||
        (!tx_only && audio_out::input(page == Loop, s.gain) != ESP_OK)) {
        stop("Codec error");
        s.page = Count;
        return;
    }
    if (uses_mic(page)) apply_source(selected);
    switch (page) {
        case Player:
            media::browse(s);
            break;
        case Recorder:
            message(media::mount() ? "48 kHz / WAV" : "Insert FAT32 TF card");
            break;
        case Spectrum:
            message("48 kHz");
            break;
        case Radio:
            message("TF: RADIO.TXT  /  B to start");
            break;
        case Loop:
            message("1 kHz   /   B to test");
            break;
        case Generator:
            message("-24 dBFS");
            break;
        default:
            message("Ready");
            break;
    }
}

void recorder(int key, bool held)
{
    if (s.confirm) {
        s.confirm = false;
        if (!key) {
            message("Paused");
            return;
        }
        bool ok     = media::finish(key == 1);
        s.recording = s.active = false;
        message(!ok ? "TF write failed" : key == 1 ? "Saved" : "Discarded");
    } else if (held && key == 1 && s.recording) {
        s.active  = false;
        s.confirm = true;
        message("Paused");
    } else if (key == 1) {
        if (!s.recording) {
            if (!media::begin_record(s)) return;
            s.recording = true;
            total       = 0;
            s.elapsed   = 0;
        }
        s.active = !s.active;
        message(s.active ? "REC" : "Paused");
    } else {
        s.gain = std::clamp(s.gain + (key - 1) * 3, 0, 24);
        if (audio_out::input(false, s.gain) != ESP_OK) stop("ADC error");
    }
}

void command(const Command &c)
{
    const int d = c.key - 1;
    if (c.volume) {
        // The track may have ended while a volume key waited in the queue.
        if (s.page == c.page && (s.page == Radio || (s.page == Player && s.browser.preview)))
            s.volume = std::clamp(s.volume + 4 * d, 0, 100);
        return;
    }
    if (s.active && (c.key < 0 || c.key == 1 || c.source != Input::Count || s.page == Player || s.page == Radio))
        audio_out::fade_out();
    if (c.source != Input::Count) {
        apply_source(c.source);
        return;
    }
    if (c.key < 0) {
        enter(c.page);
        return;
    }
    if (s.page == Count) return;
    if (s.page == Recorder) {
        recorder(c.key, c.held);
        return;
    }
    if (d && s.page == Monitor) {
        s.volume = std::clamp(s.volume + 4 * d, 0, 100);
        return;
    }
    switch (s.page) {
        case Player:
            media::player_key(s, c.key, c.held);
            break;
        case Radio:
            if (!d && s.active) {
                stop("Stopped");
                break;
            }
            radio_retry_available = true;
            tune_station(d);
            break;
        case Loop:
            if (d) s.view = (s.view + d + 3) % 3;
            s.active = !d && !s.active;
            total = s.elapsed = 0;
            phase             = 0;
            memset(quadrature, 0, sizeof(quadrature));
            message(s.active ? "Measuring 1 kHz" : "B to test");
            break;
        case Generator:
            if (d && !c.held)
                s.frequency = (s.frequency + d + 9) % 9;
            else if (d)
                s.view = (s.view + d + 3) % 3;
            else
                s.active = !s.active;
            break;
        case Spectrum:
            if (d)
                s.view = (s.view + d + 3) % 3;
            else
                s.active = !s.active;  // freeze
            break;
        default:
            s.active = !s.active;
            break;
    }
}

void process()
{
    bool output = s.active;
    int n       = frames;
    if (s.page == Generator) {
        tone(s, samples, phase);
        measure(s, samples, n);
    } else if (s.page == Player || s.page == Radio) {
        n = media::read(s, samples, frames);
        if (n <= 0) {
            audio_out::fade_out();
            if (s.page == Player) {
                media::end_preview(s, n == media::no_memory ? "Audio buffer failed"
                                      : n                   ? "Read / format error"
                                                            : nullptr);
                return;
            }
            // Retry a broken live connection once. Let queued stop and navigation
            // commands win, and require sustained playback before another retry.
            if (n == media::network_error && radio_retry_available && uxQueueMessagesWaiting(commands) == 0) {
                radio_retry_available = false;
                ESP_LOGW("radio", "Stream interrupted, reconnecting station %d", s.station + 1);
                tune_station(0);
                return;
            }
            if (n == media::no_memory)
                stop("Audio buffer failed");
            else if (n == media::network_error)
                stop("Station read failed");
            else
                stop(n ? "Stream / format error" : "End");
            s.name[0] = 0;
            return;
        }
        if (s.page == Radio && s.elapsed >= 30000) radio_retry_available = true;
        if (audio_out::set_rate(s.rate) != ESP_OK) {
            if (s.page == Player)
                media::end_preview(s, "Rate error");
            else
                stop("Rate error");
            return;
        }
        measure(s, samples, n);
    } else {
        if (audio_out::read(capture, frames) != ESP_OK) {
            stop("ADC timeout");
            vTaskDelay(50);
            return;
        }
        if (uses_mic(s.page)) {
            if (discard_frames > 0) {
                discard_frames -= frames;
                return;
            }
            if (s.source == Input::Headset) {
                // U8 feeds the TRRS mic into LIN1 only. Ignore the unused right input.
                for (int i = 0; i < frames; ++i) capture[2 * i + 1] = capture[2 * i];
            }
        }
        if (s.page == Spectrum && s.active) return;
        measure(s, capture, n);
        if (s.page == Recorder && s.active) {
            if (!media::record(capture, frames)) {
                stop("TF write failed");
                return;
            }
            total += frames;
            s.elapsed = total / deck_config::frames_per_ms;
        }
        if (s.page == Loop) {
            tone(s, samples, phase);
            loop_result(s, capture, total, quadrature);
        } else if (s.page == Monitor && output)
            memcpy(samples, capture, 2 * frames * sizeof(int16_t));
        else
            return;
    }
    if (s.page != Generator && s.page != Loop) {
        const int gain = s.volume * s.volume;
        for (int i = 0; i < 2 * n; ++i) samples[i] = int(samples[i]) * gain / 10000;
    }
    const auto written = s.page == Loop ? audio_out::write(samples, n) : audio_out::play(samples, n);
    if (written != ESP_OK) {
        if (s.page == Player)
            media::end_preview(s, "I2S write error");
        else
            stop("I2S write error");
    }
}

Page handoff_page = Count;
std::atomic<bool> returning{false};

void restart_for(Page page)
{
    next_page = cookie + page;
    ESP_LOGW("local", "restart for page=%d heap=%u", int(page), unsigned(esp_get_free_heap_size()));
    esp_restart();
}

void worker(void *)
{
    const auto started = esp_timer_get_time();
    if (handoff_page != Count) {
        // Transfer sole ownership of FATFS before browsing. The controller can
        // take another second to disconnect, so publish the list immediately.
        if (!now_playing::stop()) restart_for(handoff_page);
        if (handoff_page == Player && (media::mounted() || esp_get_free_heap_size() >= 12288)) {
            s.page = Player;
            media::browse(s);
            xQueueOverwrite(snapshots, &s);
        }
        if (!music::shutdown()) {
            ESP_LOGW("local", "BT shutdown incomplete, resuming on reboot");
            restart_for(handoff_page);
        }
    }
    stereo.reset(new (std::nothrow) int16_t[4 * frames]);
    tx_only = handoff_page == Radio || handoff_page == Player;
    if (!stereo || audio_out::init(!tx_only) != ESP_OK) {
        if (handoff_page != Count) restart_for(handoff_page);
        message("Check ES8388");
        xQueueOverwrite(snapshots, &s);
        vTaskDelete(nullptr);
        return;
    }
    samples = stereo.get();
    capture = samples + 2 * frames;
    ESP_LOGI("local", "capture ready in %u ms", unsigned((esp_timer_get_time() - started) / 1000));
    for (;;) {
        Command c;
        bool idle = s.page == Count || (!s.active && s.page != Recorder && s.page != Spectrum && s.page != Monitor);
        if (media::poll_card(s)) {
            audio_out::fade_out();
            xQueueOverwrite(snapshots, &s);
            continue;
        }
        const bool watch      = s.page == Player || s.page == Radio;
        const TickType_t wait = idle ? (watch ? pdMS_TO_TICKS(200) : portMAX_DELAY) : 0;
        if (xQueueReceive(commands, &c, wait)) {
            if (c.page == Bluetooth && c.key < 0 && c.source == Input::Count) {
                enter(Count);
                stereo.reset();
                samples = capture = nullptr;
                if (audio_out::init(false) != ESP_OK) restart_for(Bluetooth);
                music::init(true, true);
                if (music::status().state == music::State::Error) restart_for(Bluetooth);
                now_playing::start(nullptr);
                ESP_LOGI("local", "Bluetooth resumed, heap=%u", unsigned(esp_get_free_heap_size()));
                returning = false;
                vTaskDelete(nullptr);
                return;
            }
            if (handoff_page == Player && s.page == Player && c.key < 0 && c.page == Player) {
                // The first page was published before releasing Bluetooth.
                if (audio_out::set_rate(deck_config::capture_rate_hz) != ESP_OK)
                    message("Codec error");
                else if (!media::mounted())
                    media::browse(s);
            } else {
                command(c);
            }
            handoff_page = Count;
            xQueueOverwrite(snapshots, &s);
            continue;
        }
        if (idle) continue;
        process();
        xQueueOverwrite(snapshots, &s);
    }
}
}  // namespace

Page boot_page()
{
    uint32_t token = next_page;
    ESP_LOGI("local", "reset reason=%d", int(esp_reset_reason()));
    next_page = 0;
    if (esp_reset_reason() == ESP_RST_SW && token >= cookie && token < cookie + Count)
        return static_cast<Page>(token - cookie);
    return Count;  // Cold boot: show intro, then the menu. A profile switch resumes its page.
}

void start()
{
    if (!commands) commands = xQueueCreate(10, sizeof(Command));
    if (!snapshots) snapshots = xQueueCreate(1, sizeof(Status));
    if (snapshots) xQueueReset(snapshots);
    if (!commands || !snapshots || xTaskCreatePinnedToCore(worker, "audio", 6656, nullptr, 8, nullptr, 0) != pdPASS) {
        ESP_LOGE("local", "audio allocation failed");
        commands = nullptr;
    }
}

void select(Page page)
{
    static bool local_mode = false;
    if (page == Bluetooth && !local_mode) return;
    if (page == Bluetooth) {
        returning  = true;
        local_mode = false;
    } else if (!local_mode && page != Count) {
        if (returning) return;
        local_mode   = true;
        handoff_page = page;
        if (!commands || music::status().state != music::State::Error) start();
        if (!commands) restart_for(page);
    }
    if (commands) {
        Command cmd{page, -1, false};
        if (!xQueueSend(commands, &cmd, 0)) {
            if (page == Bluetooth) restart_for(page);
            ESP_LOGW("local", "busy");
        }
    }
}

bool resuming()
{
    return returning.load();
}

void key(int index, bool held)
{
    Command cmd{Count, index, held};
    if (commands) xQueueSend(commands, &cmd, 0);
}

void adjust_volume(Page page, int index)
{
    Command cmd{page, index, false, Input::Count, true};
    if (commands) xQueueSend(commands, &cmd, 0);
}

void choose(Input source)
{
    Command cmd{Count, 0, false, source};
    if (commands) xQueueSend(commands, &cmd, 0);
}

Status status()
{
    Status current;
    if (snapshots) xQueuePeek(snapshots, &current, 0);
    return current;
}
}  // namespace local
