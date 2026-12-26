#include "board/display_config.h"
#include "board/board.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <M5GFX.h>
#include <algorithm>
#include <atomic>
#include <lvgl.h>
namespace {
M5GFX lcd;
using namespace board::panel;
std::atomic<bool> request_arena{false};
std::atomic<void *> audio_arena{nullptr};
unsigned frames, transfers, sync_timeouts, max_write_us;
uint32_t flush_sum_us;
// The backlight stays off until the first complete frame is on the panel, so
// boot never shows half-drawn content. Later screen changes are written
// directly (beam-chased); there is no whole-screen fade transition.
uint8_t backlight_level = 0;
bool screen_on          = false;

void set_backlight(uint8_t level)
{
    if (level == backlight_level) return;
    backlight_level = level;
    lcd.setBrightness(level);
}
// LVGL may deliver tall, narrow dirty rectangles. Split them to fit the time
// available between the scan leaving a strip and returning to its first row.
struct ScanWindow {
    int start;
    int64_t sampled_at;
};
unsigned overlaps, invalid_samples, min_margin = panel_lines;
unsigned multi_scan_frames, max_frame_us, icon_count, icon_split, icon_max;
int64_t first_write_us, region_start;

// Returns with the bus acquired, including on a synchronization timeout.
ScanWindow sync_scan(int first, int w, int rows, int latest_start)
{
    // SPI clocks are in Hz. Convert to microseconds before rounding up to lines.
    const int write_us     = (w * rows * 16 + clocks_per_us - 1) / clocks_per_us;
    const int need_lines   = (write_us + 1200 + line_us - 1) / line_us;
    const int lo           = rows + 5;
    const int hi           = std::min(latest_start, panel_lines - need_lines - 6);
    const int64_t deadline = esp_timer_get_time() + 50000;
    while (esp_timer_get_time() < deadline) {
        // The TF card shares SPI3. Release it while waiting, but keep the
        // accepted scan sample, DMA and end sample in one M5GFX transaction.
        lcd.startWrite();
        const auto stamp = esp_timer_get_time();
        const int line   = lcd.getScanLine();
        if (line >= 0 && line < panel_lines) {
            const int rel = (line + panel_lines - first) % panel_lines;
            // A single plausible but stale line can put the transfer in the next scan.
            // Require two consistent samples inside the safe window before starting DMA.
            if (rel >= lo && rel <= hi) {
                const int check = lcd.getScanLine();
                const int next  = (check + panel_lines - first) % panel_lines;
                if (check >= 0 && check < panel_lines && next >= rel && next - rel <= 4 && next <= hi &&
                    esp_timer_get_time() - stamp < 200)
                    return {next, stamp};
            }
        }
        lcd.endWrite();
    }
    ++sync_timeouts;
    ESP_LOGW("deck", "Scan wait expired: y=%d w=%d h=%d window=%d..%d", first, w, rows, lo, hi);
    lcd.startWrite();
    return {-1, 0};
}

void write_strip(int x, int y, int w, int rows, const uint8_t *pixels, int latest_start)
{
    const ScanWindow window = sync_scan(y, w, rows, latest_start);
    const auto start        = esp_timer_get_time();
    if (!first_write_us) first_write_us = start;
    if (!region_start) region_start = start;
    lcd.pushImageDMA(x, y, w, rows, reinterpret_cast<const lgfx::swap565_t *>(pixels));
    lcd.waitDMA();
    const unsigned elapsed     = esp_timer_get_time() - start;
    const int end              = lcd.getScanLine();
    const auto sample_duration = esp_timer_get_time() - window.sampled_at;
    lcd.endWrite();
    if (window.start < 0 || end < 0 || end >= panel_lines)
        ++invalid_samples;
    else {
        const int rel = (end + panel_lines - y) % panel_lines;
        if (rel < window.start || sample_duration >= panel_lines * line_us) {
            ++overlaps;
            if (overlaps == 1)
                ESP_LOGW("deck", "scan overrun y=%d w=%d h=%d rel=%d..%d span=%u us", y, w, rows, window.start, rel,
                         unsigned(sample_duration));
        } else
            min_margin = std::min(min_margin, unsigned(panel_lines - rel));
    }
    ++transfers;
    flush_sum_us += elapsed;
    max_write_us = std::max(elapsed, max_write_us);
}

void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    const int w = lv_area_get_width(area), h = lv_area_get_height(area);
    region_start = 0;
    lv_draw_sw_rgb565_swap(data, w * h);

    // Beam-chasing presentation: split into short segments and write them
    // top-to-bottom behind the scan line without CPU rendering in between, so
    // the whole dirty rectangle flips within one panel scan.
    int seg = h;
    if (h > 38) {
        const int n   = (h + 31) / 32;
        seg           = (h + n - 1) / n;
        const float q = float(w) * 0.4f / float(line_us);  // write lines per panel line
        if (q < 1.f) {
            const int need = int(float(h - 1) * (1.f - q)) + 4;
            if (need > seg) seg = std::min(h, need);
        }
    }
    const int nseg           = (h + seg - 1) / seg;
    const int write_us_total = (w * h * 16 + clocks_per_us - 1) / clocks_per_us;
    const int overhead_us    = nseg * 240 + 300;
    const int total_lines    = (write_us_total + overhead_us + line_us - 1) / line_us;
    // Short status and metadata updates can start much closer behind the
    // scanline. Leave half a scan of headroom for Bluetooth scheduling jitter.
    const int latest = std::min(panel_lines - total_lines - 4, h <= 48 ? panel_lines / 2 : panel_lines);
    for (int row = 0; row < h; row += seg) {
        const int rows  = std::min(seg, h - row);
        const int limit = (row == 0) ? latest : panel_lines;
        write_strip(area->x1, area->y1 + row, w, rows, data + row * w * 2, limit);
    }
    if (w == 130 && h == 130) {
        const unsigned span = esp_timer_get_time() - region_start;
        ++icon_count;
        if (span >= scan_period_us) ++icon_split;
        icon_max = std::max(icon_max, span);
    }
    if (lv_display_flush_is_last(display)) {
        const unsigned span = unsigned(esp_timer_get_time() - first_write_us);
        if (span >= scan_period_us) ++multi_scan_frames;
        max_frame_us   = std::max(max_frame_us, span);
        first_write_us = 0;
        ++frames;
        if (!screen_on) {
            screen_on = true;
            set_backlight(brightness_base);
        }
    }
    lv_display_flush_ready(display);
}

constexpr size_t bytes = dma_bytes;
void *pixels, *small;
lv_display_t *display;
}  // namespace

// Only the display task changes LVGL buffers, after all synchronous DMA flushes.
void *board::loan_display(bool enable)
{
    request_arena = enable;
    for (int i = 0; i < 500; ++i) {
        void *p = audio_arena.load();
        if (bool(p) == enable) return p;
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    request_arena = false;
    return nullptr;
}

namespace board {
uint32_t millis_now()
{
    return esp_timer_get_time() / 1000;
}

bool init_panel()
{
    if (!lcd.init()) {
        ESP_LOGE("deck", "LCD init failed");
        return false;
    }
    lcd.setColorDepth(16);
    if (lcd.width() < lcd.height()) lcd.setRotation(1);
    lcd.setBrightness(0);
    ESP_LOGI("deck", "LCD %dx%d, rotation=%d, RGB565", lcd.width(), lcd.height(), lcd.getRotation());
    {
        int lo = 9999, hi = -1;
        for (int i = 0; i < 12; ++i) {
            const int l = lcd.getScanLine();
            if (l >= 0 && l < 1000) {
                lo = std::min(lo, l);
                hi = std::max(hi, l);
            }
            vTaskDelay(1);
        }
        ESP_LOGI("deck", "panel scanline sample %d..%d", lo, hi);
    }
    return true;
}

bool init_display()
{
    lv_init();
    lv_tick_set_cb(millis_now);
    pixels = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!pixels) {
        ESP_LOGE("deck", "No DMA buffer, largest available %u bytes",
                 unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_DMA)));
        return false;
    }
    display = lv_display_create(width, height);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, pixels, nullptr, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    return true;
}

void service_display()
{
    if (request_arena && !small) {
        constexpr size_t partial = fallback_bytes;
        small                    = lv_malloc(partial);
        if (small) {
            lv_display_set_buffers(display, small, nullptr, partial, LV_DISPLAY_RENDER_MODE_PARTIAL);
            audio_arena = pixels;
        }
    } else if (!request_arena && small) {
        lv_display_set_buffers(display, pixels, nullptr, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
        lv_free(small);
        small       = nullptr;
        audio_arena = nullptr;
    }
}

void report_display(uint32_t elapsed_ms)
{
    if (!frames && !transfers && !sync_timeouts) return;
    ESP_LOGI("deck", "%u frames / %lu ms, %u DMA, sync timeouts=%u, heap=%lu", frames, (unsigned long)elapsed_ms,
             transfers, sync_timeouts, (unsigned long)esp_get_free_heap_size());
    if (transfers) {
        ESP_LOGI("deck", "DMA writes=%u avg=%u us max=%u us overlaps=%u invalid=%u margin=%u lines", transfers,
                 unsigned(flush_sum_us / transfers), max_write_us, overlaps, invalid_samples, min_margin);
    }
    if (frames) ESP_LOGD("deck", "refresh span max=%u us, >=14.18ms=%u/%u", max_frame_us, multi_scan_frames, frames);
    if (icon_count) ESP_LOGD("deck", "icon refreshes=%u span_max=%u us >=14.18ms=%u", icon_count, icon_max, icon_split);
    icon_count = icon_split = icon_max = 0;
    multi_scan_frames = max_frame_us = 0;
    overlaps = invalid_samples = 0;
    min_margin                 = panel_lines;
    frames = transfers = sync_timeouts = max_write_us = flush_sum_us = 0;
}
}  // namespace board
