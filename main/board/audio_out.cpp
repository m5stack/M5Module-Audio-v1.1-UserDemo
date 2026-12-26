#include "board/hardware.h"
#include "deck_config.h"
#include "audio_out.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <atomic>
#include <algorithm>
#include <cstring>

namespace audio_out {
namespace {
constexpr char tag[] = "ES8388";
namespace hw         = board::hardware;
i2c_master_dev_handle_t dac, controller;
// M5Stack Module-Audio I2C control protocol, STM32 firmware 0x02.
// Registers used here: 0x00 microphone config (J1 LINE/MIC bias switch),
// 0x10 headphone mode, 0x11 headphone mic relay, 0x20 insertion status,
// 0x30 RGB brightness, 0x40..0x48 RGB, 0xF0 save config, 0xFE firmware version.
constexpr uint8_t mic_config = 0x00, headset_mode = 0x10, hp_mic_en = 0x11;
constexpr uint8_t hp_det = 0x20, save_config_reg = 0xF0, fw_reg = 0xFE, rgb_brightness = 0x30;
std::atomic<Headset> active_mode{Headset::Unknown};
SemaphoreHandle_t codec_lock;

// Serialize multi-register changes with BT clock changes and local mic routing.
struct CodecLock {
    CodecLock()
    {
        xSemaphoreTake(codec_lock, portMAX_DELAY);
    }
    ~CodecLock()
    {
        xSemaphoreGive(codec_lock);
    }
};

esp_err_t module_read(uint8_t index, uint8_t &value)
{
    return i2c_master_transmit_receive(controller, &index, 1, &value, 1, 50);
}

esp_err_t module_set(uint8_t index, uint8_t value)
{
    const uint8_t data[] = {index, value};
    ESP_RETURN_ON_ERROR(i2c_master_transmit(controller, data, 2, 50), tag, "module write");
    uint8_t actual = 0xff;
    ESP_RETURN_ON_ERROR(module_read(index, actual), tag, "module readback");
    ESP_RETURN_ON_FALSE(actual == value, ESP_ERR_INVALID_RESPONSE, tag, "reg %02x expected %02x got %02x", index, value,
                        actual);
    return ESP_OK;
}

// Save 0x00, 0x10 and 0x30 into STM32 flash. Flash erase/write takes about
// 20 ms; keep the lock while the module is busy.
esp_err_t save_config_locked()
{
    if (!controller) return ESP_ERR_INVALID_STATE;
    const uint8_t data[] = {save_config_reg, 0x01};
    esp_err_t err        = i2c_master_transmit(controller, data, sizeof(data), 100);
    if (err == ESP_OK) vTaskDelay(pdMS_TO_TICKS(30));
    return err;
}
i2s_chan_handle_t tx, rx;
uint32_t current_rate;
// Keep the last block until we know whether a following block exists.
// This lets a sudden stop fade real PCM down to zero before DMA auto-clear.
constexpr size_t tail_frames = 256;
int16_t *tail;
size_t pending_frames;
unsigned attack;

esp_err_t reg(uint8_t index, uint8_t value)
{
    const uint8_t bytes[] = {index, value};
    return i2c_master_transmit(dac, bytes, sizeof(bytes), 40);
}

esp_err_t init_dac()
{
    // CE is strapped low. J2 uses LOUT1 and ROUT1. Keep the ADC powered down.
    constexpr uint8_t settings[][2] =
        {
            {0x19, 0x04}, {0x01, 0x40}, {0x02, 0x00}, {0x03, 0xff}, {0x04, 0xc0},
            {0x08, 0x00}, {0x00, 0x05},  // slave, play+record mode, VMID/ENREF on
            {0x17, 0x18}, {0x18, 0x02},  // Philips I2S, 16 bits, MCLK = 256 Fs
            {0x1a, 0x00}, {0x1b, 0x00},  // digital gain 0 dB, volume applied to PCM
            {0x26, 0x00}, {0x27, 0x90}, {0x2a, 0x90}, {0x2b, 0x80}, {0x2d, 0x00},
            {0x2e, 0x00}, {0x2f, 0x00}, {0x30, 0x00}, {0x31, 0x00}, {0x04, 0x3c},
            {0x2e, 0x1e}, {0x2f, 0x1e}, {0x19, 0x00},
        };
    for (const auto &pair : settings) {
        ESP_RETURN_ON_ERROR(reg(pair[0], pair[1]), tag, "write reg %02x", pair[0]);
    }
    const uint8_t index = 0x04;
    uint8_t power       = 0;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(dac, &index, 1, &power, 1, 40), tag, "read power");
    ESP_RETURN_ON_FALSE(power == 0x3c, ESP_ERR_INVALID_RESPONSE, tag, "DACPOWER=%02x", power);
    ESP_LOGI(tag, "DACPOWER=%02x, LOUT1 + ROUT1", power);
    return ESP_OK;
}
}  // namespace

esp_err_t set_lights(const Pixels &colors, uint8_t brightness, bool verify)
{
    if (!controller || !codec_lock) return ESP_ERR_INVALID_STATE;
    if (brightness > 100) return ESP_ERR_INVALID_ARG;
    CodecLock guard;
    static int applied = -1;
    uint8_t bytes[10]  = {0x40};
    for (int i = 0; i < 3; ++i) {
        bytes[1 + i * 3] = colors[i] >> 16;
        bytes[2 + i * 3] = colors[i] >> 8;
        bytes[3 + i * 3] = colors[i];
    }
    if (brightness != applied && !brightness) {
        ESP_RETURN_ON_ERROR(module_set(0x30, 0), tag, "RGB off");
        applied = 0;
    }
    ESP_RETURN_ON_ERROR(i2c_master_transmit(controller, bytes, sizeof(bytes), 20), tag, "RGB frame");
    if (brightness != applied) {
        ESP_RETURN_ON_ERROR(module_set(0x30, brightness), tag, "RGB brightness");
        applied = brightness;
    }
    if (verify) {
        uint8_t actual[9], level;
        ESP_RETURN_ON_ERROR(module_read(0x30, level), tag, "RGB level readback");
        ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(controller, bytes, 1, actual, sizeof(actual), 30), tag,
                            "RGB readback");
        if (level != brightness || memcmp(actual, bytes + 1, sizeof(actual))) return ESP_ERR_INVALID_RESPONSE;
        ESP_LOGI(tag, "RGB verified %u%% %06x %06x %06x", level, unsigned(colors[0]), unsigned(colors[1]),
                 unsigned(colors[2]));
    }
    return ESP_OK;
}

Headset headset()
{
    return active_mode.load();
}

esp_err_t set_headset(Headset mode)
{
    if (!codec_lock || !controller || mode >= Headset::Unknown) return ESP_ERR_INVALID_STATE;
    CodecLock guard;
    uint8_t old_mode, mic;
    ESP_RETURN_ON_ERROR(module_read(headset_mode, old_mode), tag, "read pinout");
    ESP_RETURN_ON_ERROR(module_read(hp_mic_en, mic), tag, "read mic");
    if (old_mode > 1 || mic > 1) return ESP_ERR_INVALID_RESPONSE;
    if (old_mode != uint8_t(mode)) {
        ESP_RETURN_ON_ERROR(reg(0x19, 0x04), tag, "mute before switching");
        vTaskDelay(pdMS_TO_TICKS(12));
        esp_err_t err = mic ? module_set(hp_mic_en, 0) : ESP_OK;
        if (err == ESP_OK) err = module_set(headset_mode, uint8_t(mode));
        if (err != ESP_OK) module_set(headset_mode, old_mode);
        if (mic && module_set(hp_mic_en, 1) != ESP_OK) err = ESP_FAIL;
        vTaskDelay(pdMS_TO_TICKS(25));
        if (reg(0x19, 0) != ESP_OK) err = ESP_FAIL;
        uint8_t actual = 0xff;
        if (module_read(headset_mode, actual) != ESP_OK || actual > 1) actual = uint8_t(Headset::Unknown);
        active_mode = Headset(actual);
        if (err != ESP_OK || actual != uint8_t(mode)) return ESP_FAIL;
        ESP_RETURN_ON_ERROR(save_config_locked(), tag, "save headphone mode");
    }
    active_mode = mode;
    ESP_LOGI(tag, "HP_MODE readback=%d %s", int(mode), mode == Headset::CTIA ? "CTIA" : "OMTP");
    // Store only the plug standard. STM32 flash-save also persists unrelated settings.
    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open("audio_deck", NVS_READWRITE, &handle), tag, "open preferences");
    esp_err_t result = nvs_set_u8(handle, "hp_mode", uint8_t(mode));
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result;
}

esp_err_t route(Input source)
{
    if (!controller || source >= Input::Count) return ESP_ERR_INVALID_STATE;
    CodecLock guard;
    const bool hp = source == Input::Headset;
    if (hp) {
        // Protocol: confirm the headset is inserted (0x20 == 0x01) before
        // enabling the headset microphone relay.
        uint8_t inserted = 0;
        ESP_RETURN_ON_ERROR(module_read(hp_det, inserted), tag, "insert status");
        ESP_RETURN_ON_FALSE(inserted == 0x01, ESP_ERR_INVALID_STATE, tag, "headset not inserted");
    }
    // Disconnect the previous source before enabling the next one.
    ESP_RETURN_ON_ERROR(module_set(hp ? mic_config : hp_mic_en, 0), tag, "release mic");
    ESP_RETURN_ON_ERROR(module_set(hp ? hp_mic_en : mic_config, source != Input::LineIn), tag, "enable mic");
    ESP_LOGI(tag, "mic readback 0x00=%d 0x11=%d", source == Input::LineMic, hp);
    return ESP_OK;
}

esp_err_t save_config()
{
    if (!controller || !codec_lock) return ESP_ERR_INVALID_STATE;
    CodecLock guard;
    return save_config_locked();
}

static esp_err_t init_bus()
{
    i2c_master_bus_handle_t bus = nullptr;
    i2c_master_bus_config_t bus_config{};
    bus_config.i2c_port                     = hw::i2c_port;
    bus_config.sda_io_num                   = hw::sda;
    bus_config.scl_io_num                   = hw::scl;
    bus_config.clk_source                   = I2C_CLK_SRC_DEFAULT;
    bus_config.glitch_ignore_cnt            = 7;
    bus_config.flags.enable_internal_pullup = true;
    esp_err_t result                        = i2c_new_master_bus(&bus_config, &bus);
    if (result == ESP_ERR_INVALID_STATE) result = i2c_master_get_bus_handle(hw::i2c_port, &bus);
    ESP_RETURN_ON_ERROR(result, tag, "I2C bus");
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, hw::codec_address, 50), tag, "missing codec at 0x%02x",
                        hw::codec_address);
    i2c_device_config_t dev{};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address  = hw::codec_address;
    dev.scl_speed_hz    = hw::codec_bus_hz;
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev, &dac), tag, "I2C device");

    codec_lock = xSemaphoreCreateMutex();
    if (!codec_lock) return ESP_ERR_NO_MEM;
    if (i2c_master_probe(bus, hw::controller_address, 50) == ESP_OK) {
        dev.device_address = hw::controller_address;
        dev.scl_speed_hz   = hw::controller_bus_hz;  // STM32 control protocol: I2C Fast-mode
        if (i2c_master_bus_add_device(bus, &dev, &controller) == ESP_OK) {
            uint8_t fw = 0, detected = 0xff, mode = 0xff;
            if (module_read(fw_reg, fw) == ESP_OK && fw && fw != 0xff) {
                if (fw != 0x02) ESP_LOGW(tag, "STM32 firmware 0x%02x (protocol tested with 0x02)", fw);
                module_read(hp_det, detected);
                module_read(headset_mode, mode);
                // Restore before the DAC is unmuted on both BT and local boots.
                nvs_handle_t settings;
                if (nvs_flash_init() == ESP_OK && nvs_open("audio_deck", NVS_READONLY, &settings) == ESP_OK) {
                    uint8_t saved = 0xff;
                    if (nvs_get_u8(settings, "hp_mode", &saved) == ESP_OK && saved < 2 && saved != mode) {
                        if (module_set(headset_mode, saved) == ESP_OK)
                            mode = saved;
                        else
                            mode = 0xff;
                    }
                    nvs_close(settings);
                }
                if (mode < 2) active_mode = Headset(mode);
                ESP_LOGI(tag, "STM32 fw=%02x HP_DET=%d HP_MODE=%d", fw, detected, mode);
            } else {
                i2c_master_bus_rm_device(controller);
                controller = nullptr;
            }
        }
    }
    return ESP_OK;
}

esp_err_t init(bool capture)
{
    pending_frames = attack = 0;
    if (!tail) tail = static_cast<int16_t *>(calloc(tail_frames * 2, sizeof(int16_t)));
    if (!tail) return ESP_ERR_NO_MEM;
    if (!dac) ESP_RETURN_ON_ERROR(init_bus(), tag, "codec bus");
    CodecLock guard;
    if (tx) {
        ESP_RETURN_ON_ERROR(reg(0x19, 0x04), tag, "mute for capture");
        if (rx) {
            ESP_RETURN_ON_ERROR(i2s_channel_disable(rx), tag, "stop RX");
            ESP_RETURN_ON_ERROR(i2s_del_channel(rx), tag, "release RX");
            rx = nullptr;
        }
        ESP_RETURN_ON_ERROR(i2s_channel_disable(tx), tag, "stop TX");
        ESP_RETURN_ON_ERROR(i2s_del_channel(tx), tag, "release TX");
        tx = nullptr;
    }
    i2s_chan_config_t channel   = I2S_CHANNEL_DEFAULT_CONFIG(hw::i2s_port, I2S_ROLE_MASTER);
    channel.dma_desc_num        = capture ? 8 : 6;
    channel.dma_frame_num       = capture ? 384 : 192;
    channel.auto_clear_after_cb = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &tx, capture ? &rx : nullptr), tag, "TX allocation");
    i2s_std_config_t cfg{};
    cfg.clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(deck_config::initial_rate_hz);
    cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    // Basic v2.7 M5-Bus pins 24, 22, 21 and 23. S1 connects 5-6 and 1-2.
    cfg.gpio_cfg.mclk = hw::mclk;
    cfg.gpio_cfg.bclk = hw::bclk;
    cfg.gpio_cfg.ws   = hw::ws;
    cfg.gpio_cfg.dout = hw::dout;
    cfg.gpio_cfg.din  = capture ? hw::din : I2S_GPIO_UNUSED;
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(tx, &cfg), tag, "I2S standard");
    if (rx) {
        ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(rx, &cfg), tag, "I2S input");
    }
    ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), tag, "I2S enable");
    current_rate = deck_config::initial_rate_hz;
    ESP_RETURN_ON_ERROR(init_dac(), tag, "DAC init");
    if (rx) {
        ESP_RETURN_ON_ERROR(reg(0x0b, 0x00), tag, "ADC control 3");
        ESP_RETURN_ON_ERROR(reg(0x0c, 0x0c), tag, "ADC 16 bit I2S");
        ESP_RETURN_ON_ERROR(reg(0x0d, 0x02), tag, "ADC MCLK/256");
        ESP_RETURN_ON_ERROR(reg(0x0f, 0x28), tag, "ADC soft ramp");
        ESP_RETURN_ON_ERROR(reg(0x10, 0), tag, "ADC L");
        ESP_RETURN_ON_ERROR(reg(0x11, 0), tag, "ADC R");
        ESP_RETURN_ON_ERROR(reg(0x12, 0x00), tag, "ADC ALC off");
        ESP_RETURN_ON_ERROR(input(false, 0), tag, "LINE IN");
        ESP_RETURN_ON_ERROR(reg(0x03, 0x00), tag, "ADC power");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(rx), tag, "RX enable");
    }
    static const int16_t silence[384] = {};
    ESP_RETURN_ON_ERROR(write(silence, 192), tag, "I2S startup");
    ESP_LOGI(tag, "I2S stereo %lu Hz, silence written", (unsigned long)current_rate);
    return ESP_OK;
}

esp_err_t input(bool loop, int gain_db)
{
    if (!rx || gain_db < 0 || gain_db > 24) return ESP_ERR_INVALID_ARG;
    ESP_RETURN_ON_ERROR(reg(0x0a, loop ? 0x50 : 0), tag, "ADC mux");
    return reg(0x09, (gain_db / 3) * 0x11);
}

esp_err_t read(int16_t *samples, size_t frames)
{
    size_t done        = 0;
    const size_t bytes = frames * sizeof(int16_t) * 2;
    esp_err_t result   = i2s_channel_read(rx, samples, bytes, &done, 100);
    return result != ESP_OK ? result : (done == bytes ? ESP_OK : ESP_ERR_TIMEOUT);
}

esp_err_t set_rate(uint32_t hz)
{
    CodecLock guard;
    if (current_rate == hz) return ESP_OK;
    ESP_RETURN_ON_ERROR(fade_out(), tag, "clock change fade");
    i2s_std_clk_config_t clock = I2S_STD_CLK_DEFAULT_CONFIG(hz);
    ESP_RETURN_ON_ERROR(reg(0x19, 0x04), tag, "mute");
    if (rx) ESP_RETURN_ON_ERROR(i2s_channel_disable(rx), tag, "pause RX");
    ESP_RETURN_ON_ERROR(i2s_channel_disable(tx), tag, "pause");
    ESP_RETURN_ON_ERROR(i2s_channel_reconfig_std_clock(tx, &clock), tag, "rate");
    if (rx) ESP_RETURN_ON_ERROR(i2s_channel_reconfig_std_clock(rx, &clock), tag, "RX rate");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), tag, "resume");
    if (rx) ESP_RETURN_ON_ERROR(i2s_channel_enable(rx), tag, "resume RX");
    ESP_RETURN_ON_ERROR(reg(0x19, 0x00), tag, "unmute");
    current_rate = hz;
    return ESP_OK;
}

esp_err_t write(const int16_t *samples, size_t frames)
{
    size_t written     = 0;
    const size_t bytes = frames * 2 * sizeof(int16_t);
    esp_err_t result   = i2s_channel_write(tx, samples, bytes, &written, 80);
    if (result != ESP_OK) return result;
    return written == bytes ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t fade_out()
{
    const size_t count = pending_frames;
    pending_frames = attack = 0;
    if (!count) return ESP_OK;
    const int divisor = count > 1 ? int(count - 1) : 1;
    for (size_t i = 0; i < count; ++i) {
        const int gain  = int(count - 1 - i);
        tail[2 * i]     = int(tail[2 * i]) * gain / divisor;
        tail[2 * i + 1] = int(tail[2 * i + 1]) * gain / divisor;
    }
    ESP_RETURN_ON_ERROR(write(tail, count), tag, "fade out");
    memset(tail, 0, tail_frames * 2 * sizeof(*tail));
    return write(tail, tail_frames);
}

esp_err_t play(const int16_t *samples, size_t frames)
{
    if (!samples || !frames || frames > tail_frames) return ESP_ERR_INVALID_ARG;
    if (std::all_of(samples, samples + frames * 2, [](int16_t v) { return v == 0; })) {
        if (pending_frames) return fade_out();
        return write(samples, frames);
    }
    if (pending_frames) {
        const size_t count = pending_frames;
        pending_frames     = 0;
        ESP_RETURN_ON_ERROR(write(tail, count), tag, "PCM");
    }
    const unsigned ramp = std::max(1u, unsigned(current_rate / 100));
    for (size_t i = 0; i < frames; ++i) {
        tail[2 * i]     = int(samples[2 * i]) * int(attack) / int(ramp);
        tail[2 * i + 1] = int(samples[2 * i + 1]) * int(attack) / int(ramp);
        if (attack < ramp) ++attack;
    }
    pending_frames = frames;
    return ESP_OK;
}
}  // namespace audio_out
