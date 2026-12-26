#pragma once
#include "deck_config.h"
#include "assets/assets.h"
#include "ui_language.h"
#include <lvgl.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace menu_art {
// Keep the application order aligned with kHome. Each size is rasterized separately.
struct App {
    ui_language::Label title, subtitle, detail;
};
constexpr App apps[] = {
    {{"蓝牙音箱", "Bluetooth"},
     {"Bluetooth", "Wireless speaker"},
     {deck_config::device_name, deck_config::device_name}},
    {{"语音备忘录", "Recorder"}, {"Voice Memos", "Voice memos"}, {"WAV · 48 kHz", "WAV · 48 kHz"}},
    {{"TF 音乐", "TF Music"}, {"Local Music", "Local playback"}, {"浏览文件", "Browse files"}},
    {{"网络电台", "Radio"}, {"Internet Radio", "Internet radio"}, {"HTTP · HLS", "HTTP · HLS"}},
    {{"频谱分析", "Spectrum"}, {"Spectrum", "Audio analyzer"}, {"FFT · 波形 · 电平", "FFT · Wave · Level"}},
    {{"直通监听", "Monitor"}, {"Monitor", "Direct monitoring"}, {"ES8388", "ES8388"}},
    {{"信号发生", "Generator"}, {"Generator", "Test tones"}, {"50 Hz – 10 kHz", "50 Hz – 10 kHz"}},
    {{"回环测试", "Loopback"}, {"Loopback", "Signal test"}, {"DAC → ADC", "DAC → ADC"}},
};
constexpr int count = sizeof(apps) / sizeof(apps[0]);
static_assert(count == sizeof(assets::kTints) / sizeof(assets::kTints[0]));

// Icon and text share a short transition. The backdrop has its own clock.
struct Transition {
    int from         = 0;
    uint8_t opacity  = 255;
    uint32_t last_ms = 0;

    bool active() const
    {
        return opacity < 255;
    }
    int label(int target) const
    {
        return opacity < 128 ? from : target;
    }
    uint8_t label_opacity() const
    {
        return 64 + std::abs(255 - 2 * opacity) * 191 / 255;
    }

    void begin(int focus, uint32_t now)
    {
        if (opacity >= 128) from = focus;
        opacity = 0;
        last_ms = now - 20;
    }

    void advance(uint32_t now)
    {
        constexpr uint32_t duration_ms = 165;
        uint32_t elapsed               = now - last_ms;
        if (elapsed < 16) return;
        last_ms             = now;
        elapsed             = std::min(elapsed, duration_ms);
        const unsigned next = opacity + (elapsed * 255 + duration_ms / 2) / duration_ms;
        opacity             = next >= 255 ? 255 : next;
    }
};

constexpr lv_area_t title_area{144, 0, 319, 99};

struct Background {
    uint32_t rgb    = assets::kTints[0];
    uint32_t origin = rgb, target = rgb, last_ms = 0;
    uint32_t elapsed = 0, duration = 0;

    // Foreground work does not count towards color interpolation.
    void pause(uint32_t now)
    {
        last_ms = now;
    }

    void retarget(int focus, uint32_t now)
    {
        origin       = rgb;
        target       = assets::kTints[focus];
        last_ms      = now;
        elapsed      = 0;
        int distance = 0;
        for (int shift : {0, 8, 16}) {
            const int a = (origin >> shift) & 255, b = (target >> shift) & 255;
            distance = std::max(distance, std::abs(a - b));
        }
        // Keep quick neighbouring changes short, with extra steps for
        // opposite hues. The panel can take several scans per RGB sample.
        duration = std::max(420, distance * 6);
    }

    bool advance(uint32_t now)
    {
        if (rgb == target) return false;
        const uint32_t delta = now - last_ms;
        // A key can sample lv_tick_get() just after this loop's timestamp.
        if (int32_t(delta) < 32) return false;
        last_ms                 = now;
        elapsed                 = std::min(duration, elapsed + std::min<uint32_t>(delta, 84));
        const uint32_t previous = rgb;
        rgb                     = 0;
        for (int shift : {0, 8, 16}) {
            const unsigned a = (origin >> shift) & 255, b = (target >> shift) & 255;
            const unsigned value = (a * (duration - elapsed) + b * elapsed + duration / 2) / duration;
            rgb |= value << shift;
        }
        return rgb != previous;
    }
};

// Each foreground area fits in one 56-row display buffer.
inline void invalidate_transition(lv_obj_t *screen)
{
    constexpr lv_area_t icon_area{12, 12, 141, 141};
    lv_obj_invalidate_area(screen, &icon_area);
    lv_obj_invalidate_area(screen, &title_area);
}

// Recreate the original full-width theme down to #121212. Build just eight
// pixels per row and repeat them in LVGL's synchronous RGB565 partial buffer.
// Absolute dither coordinates also keep narrow key/text repaints seamless.
inline void backdrop(lv_layer_t *layer, uint32_t tint)
{
    static constexpr uint8_t bayer[8][8] = {{0, 48, 12, 60, 3, 51, 15, 63}, {32, 16, 44, 28, 35, 19, 47, 31},
                                            {8, 56, 4, 52, 11, 59, 7, 55},  {40, 24, 36, 20, 43, 27, 39, 23},
                                            {2, 50, 14, 62, 1, 49, 13, 61}, {34, 18, 46, 30, 33, 17, 45, 29},
                                            {10, 58, 6, 54, 9, 57, 5, 53},  {42, 26, 38, 22, 41, 25, 37, 21}};
    const auto &area                     = layer->phy_clip_area;
    const int width                      = lv_area_get_width(&area);
    for (int y = area.y1; y <= area.y2; ++y) {
        auto *row = static_cast<uint16_t *>(
            lv_draw_buf_goto_xy(layer->draw_buf, area.x1 - layer->buf_area.x1, y - layer->buf_area.y1));
        auto level = [tint, y](int shift, int max) {
            const int top = (tint >> shift) & 255;
            return ((top * (239 - y) + 18 * y) * max * 64 + 30472) / (239 * 255);
        };
        const int r = level(16, 31), g = level(8, 63), b = level(0, 31);
        for (int x = 0; x < std::min(8, width); ++x) {
            const int d = bayer[y & 7][(area.x1 + x) & 7];
            row[x]      = (((r + d) >> 6) << 11) | (((g + d) >> 6) << 5) | ((b + d) >> 6);
        }
        for (int n = 8; n < width; n *= 2) std::memcpy(row + n, row, std::min(n, width - n) * sizeof(*row));
    }
}

// LVGL queues the image descriptor, so keep one stable descriptor per source.
inline lv_image_dsc_t images[assets::A_COUNT]{};
inline void init(const uint8_t *blob)
{
    for (int i = 0; i < assets::A_COUNT; ++i) {
        const auto &info    = assets::kInfo[i];
        auto &image         = images[i];
        image.header.magic  = LV_IMAGE_HEADER_MAGIC;
        image.header.cf     = LV_COLOR_FORMAT_RGB565;
        image.header.w      = info.w;
        image.header.h      = info.h;
        image.header.stride = info.stride;
        image.data_size     = info.h * info.stride;
        image.data          = blob + info.offset;
    }
}

inline void icon(lv_layer_t *layer, assets::Id first, int index, int x, int y, uint8_t opacity = 255)
{
    const auto &icon = images[first + index];
    lv_area_t bounds{x, y, x + icon.header.w - 1, y + icon.header.h - 1};
    const auto &clip = layer->phy_clip_area;
    if (bounds.x2 < clip.x1 || bounds.y2 < clip.y1 || x > clip.x2 || y > clip.y2) return;
    lv_draw_image_dsc_t draw;
    lv_draw_image_dsc_init(&draw);
    draw.src = &icon;
    draw.opa = opacity;
    // Supplied icons are rounded-square tiles; clip the corners on the panel.
    draw.clip_radius = (icon.header.w * 79 + 163) / 326;
    lv_draw_image(layer, &draw, &bounds);
}

// Cross-fade the two flash tiles in one pass in the LVGL partial buffer.
// Only the moving icon has this fast path. LVGL clips all partial repaints.
inline void home_icon(lv_layer_t *layer, int focus, const Transition &slide)
{
    auto clip = layer->phy_clip_area;
    if (!slide.active() || clip.x1 != 12 || clip.y1 != 12 || clip.x2 != 141 || clip.y2 != 141 ||
        layer->buf_area.x1 != 12 || layer->buf_area.y1 != 12) {
        if (slide.active()) icon(layer, assets::A_ICON_130_0, slide.from, 12, 12);
        icon(layer, assets::A_ICON_130_0, focus, 12, 12, slide.opacity);
        return;
    }
    const auto *src      = reinterpret_cast<const uint16_t *>(images[assets::A_ICON_130_0 + slide.from].data);
    const auto *dst      = reinterpret_cast<const uint16_t *>(images[assets::A_ICON_130_0 + focus].data);
    const uint32_t alpha = (slide.opacity + 4) >> 3;
    // Separate R/B and G into 5-bit guarded lanes for one packed multiply.
    constexpr uint32_t mask = 0x07e0f81f;
    for (int y = 0; y < 130; ++y) {
        auto *row       = static_cast<uint16_t *>(lv_draw_buf_goto_xy(layer->draw_buf, 0, y));
        const int dy    = 32 - std::min(y, 129 - y);
        const int inset = dy > 0 ? int(32.5f - std::sqrt(1024.f - (dy - .5f) * (dy - .5f))) : 0;
        for (int x = inset; x < 130 - inset; ++x) {
            const uint32_t a = src[x], b = dst[x];
            const uint32_t first  = (a | (a << 16)) & mask;
            const uint32_t second = (b | (b << 16)) & mask;
            const uint32_t mix    = ((first * (32 - alpha) + second * alpha) >> 5) & mask;
            row[x]                = uint16_t(mix | (mix >> 16));
        }
        src += 130;
        dst += 130;
    }
}

inline void strip(lv_layer_t *layer, int focus, uint8_t opacity = 255)
{
    for (int i = 0; i < count; ++i) {
        const int cx = 27 + i * 38;
        if (i == focus)
            icon(layer, assets::A_ICON_32_0, i, cx - 16, 145, opacity);
        else
            icon(layer, assets::A_ICON_26_0, i, cx - 13, 148, uint8_t((195 * int(opacity) + 127) / 255));
    }
}
}  // namespace menu_art
