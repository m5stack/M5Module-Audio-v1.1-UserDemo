#pragma once
#include <cstddef>
#include <cstdint>

namespace board::panel {
inline constexpr int width = 320, height = 240;
inline constexpr uint8_t brightness_base = 165;
// ILI9342C scanline readings include four blanking lines. Budget for the fastest scan.
inline constexpr int panel_lines    = height + 4;
inline constexpr int clocks_per_us  = 40;
inline constexpr int scan_period_us = 14180;
inline constexpr int line_us        = 55;

// Keep the menu tile in one flush. AAC borrows this buffer while LVGL uses a smaller one.
inline constexpr size_t dma_bytes      = width * 56 * sizeof(uint16_t);
inline constexpr size_t fallback_bytes = width * 10 * sizeof(uint16_t);
static_assert(dma_bytes >= 130 * 130 * sizeof(uint16_t));
}  // namespace board::panel
