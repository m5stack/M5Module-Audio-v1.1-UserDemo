#pragma once
#include <cstdint>

// Shared by the UI, Bluetooth and media workers. Keep this header independent of ESP-IDF.
namespace deck_config {
inline constexpr char device_name[]       = "M5 Audio Deck";
inline constexpr uint32_t initial_rate_hz = 44100;
inline constexpr uint32_t capture_rate_hz = 48000;
static_assert(capture_rate_hz % 1000 == 0);
inline constexpr uint32_t frames_per_ms = capture_rate_hz / 1000;
inline constexpr uint32_t hold_ms       = 800;
inline constexpr uint32_t key_sample_us = 4000;
}  // namespace deck_config
