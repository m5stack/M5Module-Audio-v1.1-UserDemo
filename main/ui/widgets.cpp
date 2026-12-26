#include "deck_config.h"
#include "ui/context.h"

namespace deck {
void app_title(int index, const char *title, const char *sub)
{
    menu_art::icon(layer, A_ICON_130_0, index, 12, 12);
    tl(156, 21, deck_config::device_name, F13, W, 199);
    tl(156, 49, title, FD26, W);
    tl(156, 75, sub, F13, W, 176);
}

void header(const char *title, const char *subtitle, const char *state)
{
    menu_art::icon(layer, A_ICON_38_0, ui.focus, 14, 12);
    tl(63, 21, title, FD20, W);
    tl(63, 43, subtitle, F13, W, 182);
    tr(305, 21, state, F13, W, 220);
}

void volume_panel(int volume)
{
    rrect(0, 0, 320, 240, C_BG, 0, 170);
    rrect(28, 50, 264, 85, 0x16191f, 16);
    char value[16];
    snprintf(value, sizeof(value), "%d", volume);
    tl(48, 77, pick("音量", "Volume"), FD20, W);
    tr(269, 77, value, FD20, W);
    progress(48, 105, 222, motion::volume_fraction(volume));
    controls({LV_SYMBOL_MINUS, nullptr}, {LV_SYMBOL_OK, nullptr}, {LV_SYMBOL_PLUS, nullptr});
}

void playback_controls(bool playing, const char *back)
{
    controls({LV_SYMBOL_PREV, pick("长按:音量", "Hold: Volume")}, {playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, back},
             {LV_SYMBOL_NEXT, pick("下一曲", "Next track")});
}

extern const uint8_t vinyl_cover[] asm("_binary_vinyl_rgb565_start");
constexpr int vinyl_side = 130;

void draw_art(int x, int y, int size, const uint16_t *cover)
{
    if (!visible(x - 3, y, size + 6, size + 6)) return;
    if (size == 130) {
        rrect(x - 3, y + 1, size + 6, size + 5, 0, 6, 35);
        rrect(x - 1, y + 2, size + 2, size + 1, 0, 4, 54);
    }
    const int side = cover ? now_playing::side : vinyl_side;
    static lv_image_dsc_t image{};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf    = LV_COLOR_FORMAT_RGB565;
    image.header.w = image.header.h = side;
    image.header.stride             = side * 2;
    image.data_size                 = side * side * 2;
    image.data                      = cover ? reinterpret_cast<const uint8_t *>(cover) : vinyl_cover;
    lv_draw_image_dsc_t art;
    lv_draw_image_dsc_init(&art);
    art.src     = &image;
    art.pivot   = {0, 0};
    art.scale_x = art.scale_y = (size * LV_SCALE_NONE + side / 2) / side;
    art.antialias             = 1;
    lv_area_t bounds{x, y, x + side - 1, y + side - 1};
    lv_draw_image(layer, &art, &bounds);
}

int peak_cells(int peak, int cells)
{
    const float db = 20.f * log10f((float(peak) + 1.f) / 32768.f);
    return std::clamp(int((db + 60.f) / 60.f * cells), 0, cells);
}

void draw_scope(int x0, int n, int x1, int cy, int amp, float scale, bool active)
{
    const int step = 4;
    int prev       = cy;
    for (int i = 0; i < n; ++i) {
        int y = cy;
        if (active) {
            const int idx = i * 256 / n;
            const float v = std::clamp(float(sound.signal[idx]) * scale, -1.f, 1.f);
            y             = cy - int(lroundf(v * amp));
        }
        const int lo = std::clamp(std::min(prev, y) - 1, cy - amp, cy + amp);
        const int hi = std::clamp(std::max(prev, y) + 1, cy - amp, cy + amp);
        const int x  = x0 + i * step;
        if (x + 3 > x1) break;
        rrect(x, lo, 3, hi - lo + 1, mixc(ui.page == Generator ? 0xffc18e : 0x90eade, W, float(i) / float(n - 1)), 1);
        prev = y;
    }
}

void scale_labels(const char *left, const char *middle, const char *right)
{
    tl(15, 165, left, F11, W, 166);
    tc(160, 165, middle, F11, W, 166);
    tr(305, 165, right, F11, W, 166);
}

void meters(bool on)
{
    for (int channel = 0; channel < 2; ++channel) {
        const int cy = 86 + channel * 39;
        tl(15, cy, channel ? "R" : "L", F15, W);
        const int fill = on ? peak_cells(sound.peaks[channel], 27) : 0;
        for (int i = 0; i < 27; ++i) {
            const uint32_t color = mixc(0x7de7d9, W, i / 26.f);
            rrect(37 + i * 10, cy - 10, 7, 20, color, 3, i < fill ? 255 : 46);
        }
    }
}

void panel(const char *title)
{
    rrect(0, 0, 320, 240, C_BG, 0, 73);
    rrect(14, 13, 292, 156, mixc(kTints[ui.focus], C_BG, .76f), 16);
    if (motion::selection_y >= 0) rrect(23, motion::selection_y - 15, 274, 30, W, 9, 36);
    tl(30, 38, title, FD20, W);
}
}  // namespace deck
