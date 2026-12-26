#include "lights.h"
#include "lvgl.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace lights {
namespace {
using audio_out::Pixels;
constexpr Pixels palette = {0x55dbff, 0xbafb50, 0xff7862};
Config saved, current;
Pixels last;
int last_level = -1;
bool healthy   = true;
uint32_t retry_at;

uint32_t dim(uint32_t color, int strength)
{
    strength     = std::clamp(strength, 0, 255);
    uint32_t out = 0;
    for (int bit = 0; bit <= 16; bit += 8) {
        out |= (((color >> bit) & 255) * strength / 255) << bit;
    }
    return out;
}

bool send(const Pixels &rgb, bool verify = false)
{
    const int level = current.mode == Off ? 0 : current.brightness;
    if (!verify && healthy && level == last_level && !memcmp(rgb, last, sizeof(last))) return false;
    uint32_t now = lv_tick_get();
    if (!verify && !healthy && int32_t(now - retry_at) < 0) return false;
    const bool check = verify || last_level != level || !healthy;
    esp_err_t err    = audio_out::set_lights(rgb, level, check);
    if (err != ESP_OK) {
        if (healthy || verify) ESP_LOGW("lights", "RGB unavailable: %s", esp_err_to_name(err));
        retry_at = now + 1500;
        healthy  = false;
        return true;
    }
    healthy    = true;
    last_level = level;
    memcpy(last, rgb, sizeof(last));
    return true;
}

int pulse(uint32_t ms, unsigned period)
{
    return 32 + int(111 * (1 - cosf(6.2831853f * (ms % period) / period)));
}

bool effects(uint32_t now, const Pixels &follow, bool verify = false)
{
    Pixels frame{};
    switch (current.mode) {
        case Follow:
            return send(follow, verify);
        case Solid:
            return send(palette, verify);
        case Gradient:
            for (int i = 0; i < 3; ++i) {
                auto t   = now + 560 * i;
                frame[i] = (pulse(t, 4800) << 16) | (pulse(t + 1600, 4800) << 8) | pulse(t + 3200, 4800);
            }
            break;
        default:
            break;
    }
    return send(frame, verify);
}

void spectrum(uint32_t now, const uint8_t *bands)
{
    constexpr int edges[] = {0, 2, 10, 32};
    Pixels rgb{};
    for (int i = 0; i < 3; ++i) {
        int peak = *std::max_element(bands + edges[i], bands + edges[i + 1]);
        rgb[i]   = dim(palette[i], 6 + peak * 249 / 74);
    }
    effects(now, rgb);
}
}  // namespace

void init()
{
    nvs_handle_t nvs;
    if (nvs_flash_init() == ESP_OK && nvs_open("audio_deck", NVS_READONLY, &nvs) == ESP_OK) {
        uint16_t data;
        if (nvs_get_u16(nvs, "lights", &data) == ESP_OK && data / 256 < ModeCount && (data & 255) >= 5 &&
            (data & 255) <= 100) {
            saved = {Mode(data >> 8), uint8_t(data)};
        }
        nvs_close(nvs);
    }
    current = saved;
    ESP_LOGI("lights", "mode=%u brightness=%u", current.mode, current.brightness);
}

void edit()
{
    current = saved;
}
void cancel()
{
    current = saved;
}
bool ok()
{
    return healthy;
}
Config preview()
{
    return current;
}
const Pixels &colors()
{
    return last;
}

void adjust(int direction, bool brightness)
{
    if (brightness)
        current.brightness = std::clamp(int(current.brightness) + 5 * direction, 5, 100);
    else
        current.mode = Mode((int(current.mode) + direction + ModeCount) % ModeCount);
}

bool save()
{
    const Pixels frame = {last[0], last[1], last[2]};
    effects(lv_tick_get(), frame, true);
    if (!healthy) return false;
    esp_err_t cfg = audio_out::save_config();
    if (cfg != ESP_OK) {
        ESP_LOGE("lights", "STM32 config save failed: %s", esp_err_to_name(cfg));
        return false;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("audio_deck", NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_u16(nvs, "lights", (current.mode << 8) | current.brightness);
        if (err == ESP_OK) err = nvs_commit(nvs);
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE("lights", "save failed: %s", esp_err_to_name(err));
        return false;
    }
    saved = current;
    ESP_LOGI("lights", "saved mode=%u brightness=%u", saved.mode, saved.brightness);
    return true;
}

void intro(uint32_t elapsed)
{
    Pixels frame{};
    if (current.mode != Off) {
        for (int i = 0; i < 3; ++i) {
            const int age = int(elapsed) - i * 280;
            frame[i]      = dim(palette[i], std::clamp(age, 0, 255));
        }
    }
    send(frame);
}

bool demo(uint32_t now)
{
    Pixels frame{};
    for (int i = 0; i < 3; ++i) frame[i] = dim(palette[i], pulse(now + 440 * i, 1500));
    return effects(now, frame);
}

void menu(uint32_t now, uint32_t accent)
{
    const Pixels frame = {dim(accent, 44), accent, dim(accent, 44)};
    effects(now, frame);
}

void bluetooth(uint32_t now, music::State state, const uint8_t *bands)
{
    if (state == music::State::Playing) return spectrum(now, bands);
    uint32_t color = state == music::State::Error ? 0xff3333 : 0x267dff;
    if (state == music::State::Pairing) color = dim(color, pulse(now, 2100));
    const Pixels frame = {0, color, 0};
    effects(now, frame);
}

void audio(uint32_t now, const local::Status &s, const uint8_t *bands, uint32_t accent)
{
    if ((s.active && (s.page == deck::Player || s.page == deck::Radio)) || s.page == deck::Spectrum)
        return spectrum(now, bands);
    Pixels frame = {0, dim(accent, 80), 0};
    if (s.page == deck::Recorder || s.page == deck::Monitor) {
        frame[0] = dim(0x36ff99, std::min(255, s.peaks[0] / 32));
        frame[2] = dim(0x36ff99, std::min(255, s.peaks[1] / 32));
        if (s.recording) frame[1] = s.active ? 0xff1010 : dim(0xff8500, pulse(now, 1600));
    } else if (s.page == deck::Generator && s.active) {
        frame[s.frequency / 3] = accent;
    } else if (s.page == deck::Loop && s.active) {
        frame[0] = s.view == 2 ? 0 : accent;
        frame[2] = s.view == 1 ? 0 : accent;
    }
    effects(now, frame);
}
}  // namespace lights
