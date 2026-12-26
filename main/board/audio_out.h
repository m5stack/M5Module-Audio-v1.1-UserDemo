#pragma once
#include "esp_err.h"
#include <stddef.h>
#include <stdint.h>

namespace audio_out {
enum class Input : uint8_t { LineIn, LineMic, Headset, Count };
enum class Headset : uint8_t { CTIA, OMTP, Unknown };
// Colors are in 0xRRGGBB order, from LED1 to LED3.
using Pixels = uint32_t[3];
esp_err_t set_lights(const Pixels &colors, uint8_t brightness, bool verify = false);
Headset headset();
esp_err_t set_headset(Headset mode);
esp_err_t route(Input source);
esp_err_t save_config();
esp_err_t init(bool capture = false);
esp_err_t input(bool loop, int gain_db);
// All PCM counts are stereo frames. Each frame holds two interleaved signed 16-bit samples.
esp_err_t read(int16_t *samples, size_t frames);
esp_err_t set_rate(uint32_t hz);
esp_err_t write(const int16_t *samples, size_t frames);
// Only the active profile's audio worker owns the delayed PCM block.
esp_err_t play(const int16_t *samples, size_t frames);
esp_err_t fade_out();
}  // namespace audio_out
