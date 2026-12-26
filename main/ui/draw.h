#pragma once
#include "deck_config.h"
#include <lvgl.h>
#include <cstdint>

namespace deck {
/* ------------------------------------------------------------------ tokens */
constexpr uint32_t W     = 0xfffdf9;
constexpr uint32_t C_BG  = 0x0b0c10;
constexpr uint32_t C_RED = 0xff807c;
extern const lv_font_t *FD26, *FD20, *F15, *F13, *F11, *FN34, *FCN, *icons;
extern lv_layer_t *layer;
extern uint8_t fade_opa;
inline bool visible(int x, int y, int w, int h)
{
    if (!layer) return true;
    const lv_area_t &c = layer->phy_clip_area;
    return !(x > c.x2 || y > c.y2 || x + w - 1 < c.x1 || y + h - 1 < c.y1);
}
inline uint8_t fo(uint8_t opa)
{
    return fade_opa == 255 ? opa : uint8_t((int(opa) * int(fade_opa) + 127) / 255);
}

uint32_t mixc(uint32_t a, uint32_t b, float t);
void rrect(int x, int y, int w, int h, uint32_t color, int r = 0, uint8_t opa = 255);
void circle(int cx, int cy, int r, uint32_t color, uint8_t opa = 255);
void text(int x, int w, int cy, const char *str, const lv_font_t *font, uint32_t color,
          lv_text_align_t align = LV_TEXT_ALIGN_CENTER, uint8_t opa = 255);
void tc(int cx, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o = 255);
void tl(int x, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o = 255);
void tr(int xr, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o = 255);
int text_width(const char *s, const lv_font_t *font);
void ellipsize(char *dst, size_t cap, const char *src, const lv_font_t *font, int max_w);
void eq_bars(int x, int cy, uint32_t color, float t, bool animate, uint8_t opa = 255);
void arc(int cx, int cy, int r, float start, float end, int width, uint32_t color, uint8_t opa = 255,
         bool round = true);
void ring(int cx, int cy, int r, uint32_t color, int width, uint8_t opa = 255);
void line(float x1, float y1, float x2, float y2, uint32_t color, int width = 1, uint8_t opa = 255, bool round = true);
void polyline(const float *pts, int n, uint32_t color, int width = 2, uint8_t opa = 255, bool close = false);

struct Action {
    const char *symbol;
    const char *label;
};

constexpr uint32_t ctl_shake_ms   = 200;
constexpr uint32_t ctl_shatter_ms = deck_config::hold_ms;
constexpr uint32_t ctl_burst_ms   = 150;
constexpr uint32_t boot_ms        = 1750;
void controls(Action left, Action middle, Action right);
const char *menu_hint();
const char *source_hint();
const char *cancel_hint();
void progress(int x, int y, int width, float amount);
void choice(int y, const char *label, const char *detail, bool selected);
void app_title(int index, const char *title, const char *sub);
void header(const char *title, const char *subtitle, const char *state);
void volume_panel(int volume);
void playback_controls(bool playing, const char *back);
void draw_art(int x, int y, int size, const uint16_t *cover);
int peak_cells(int peak, int cells);
void draw_scope(int x0, int n, int x1, int cy, int amp, float scale, bool active);
void scale_labels(const char *left, const char *middle, const char *right);
void meters(bool on);
void panel(const char *title);
}  // namespace deck
