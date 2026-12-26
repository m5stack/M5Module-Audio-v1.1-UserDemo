#include "ui/draw.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace deck {
// Multiplier for element-level fades (home screen reveal after the splash).
// Background and the main icon stay opaque; only text/strip/controls use it.
uint8_t fade_opa = 255;
uint32_t mixc(uint32_t a, uint32_t b, float t)
{
    t            = t < 0 ? 0 : (t > 1 ? 1 : t);
    const int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
    const int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
    return (uint32_t(ar + (br - ar) * t) << 16) | (uint32_t(ag + (bg - ag) * t) << 8) | uint32_t(ab + (bb - ab) * t);
}

void rrect(int x, int y, int w, int h, uint32_t color, int r, uint8_t opa)
{
    if (w <= 0 || h <= 0 || !visible(x, y, w, h)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa   = fo(opa);
    d.radius   = r;
    lv_area_t a{x, y, x + w - 1, y + h - 1};
    lv_draw_rect(layer, &d, &a);
}

void circle(int cx, int cy, int r, uint32_t color, uint8_t opa)
{
    rrect(cx - r, cy - r, r * 2, r * 2, color, r, opa);
}

void text(int x, int w, int cy, const char *str, const lv_font_t *font, uint32_t color, lv_text_align_t align,
          uint8_t opa)
{
    if (!str || !str[0]) return;
    if (!visible(x, cy - 28, w, 56)) return;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font         = font;
    d.text         = str;
    d.text_local   = true;
    d.color        = lv_color_hex(color);
    d.align        = align;
    d.opa          = fo(opa);
    const int half = (font == FCN) ? 13 : font->line_height / 2;
    const int top  = cy - half;
    lv_area_t a{x, top, x + w - 1, top + font->line_height - 1};
    lv_draw_label(layer, &d, &a);
}

void tc(int cx, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o)
{
    text(cx - 160, 320, cy, s, f, c, LV_TEXT_ALIGN_CENTER, o);
}

void tl(int x, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o)
{
    text(x, 320 - x, cy, s, f, c, LV_TEXT_ALIGN_LEFT, o);
}

void tr(int xr, int cy, const char *s, const lv_font_t *f, uint32_t c, uint8_t o)
{
    text(xr - 300, 300, cy, s, f, c, LV_TEXT_ALIGN_RIGHT, o);
}

int text_width(const char *s, const lv_font_t *font)
{
    lv_point_t sz{};
    lv_text_get_size(&sz, s, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

// Fit a dynamic UTF-8 string into max_w with an ASCII ".." suffix.
void ellipsize(char *dst, size_t cap, const char *src, const lv_font_t *font, int max_w)
{
    if (!cap) return;
    snprintf(dst, cap, "%s", src ? src : "");
    if (text_width(dst, font) <= max_w) return;
    char tmp[96];
    while (dst[0]) {
        size_t n = strlen(dst);
        while (n > 0 && (uint8_t(dst[n - 1]) & 0xC0) == 0x80) --n;
        if (n > 0) --n;
        dst[n] = 0;
        snprintf(tmp, sizeof(tmp), "%s..", dst);
        if (text_width(tmp, font) <= max_w) {
            snprintf(dst, cap, "%s", tmp);
            return;
        }
    }
    snprintf(dst, cap, "..");
}

void eq_bars(int x, int cy, uint32_t color, float t, bool animate, uint8_t opa)
{
    for (int i = 0; i < 3; ++i) {
        const float v =
            animate ? std::fabs(std::sin(t * 6.f + i * 1.4f) * 0.6f + std::sin(t * 9.f + i * 0.7f) * 0.4f) : 0.3f;
        const int h = 4 + int(v * 8);
        rrect(x + i * 4, cy - h / 2, 2, h, color, 1, opa);
    }
}

void arc(int cx, int cy, int r, float start, float end, int width, uint32_t color, uint8_t opa, bool round)
{
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x    = cx;
    d.center.y    = cy;
    d.radius      = r;
    d.start_angle = start;
    d.end_angle   = end;
    d.width       = width;
    d.color       = lv_color_hex(color);
    d.opa         = fo(opa);
    d.rounded     = round;
    lv_draw_arc(layer, &d);
}

void ring(int cx, int cy, int r, uint32_t color, int width, uint8_t opa)
{
    arc(cx, cy, r, 0, 360, width, color, opa, false);
}

void line(float x1, float y1, float x2, float y2, uint32_t color, int width, uint8_t opa, bool round)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x        = x1;
    d.p1.y        = y1;
    d.p2.x        = x2;
    d.p2.y        = y2;
    d.color       = lv_color_hex(color);
    d.width       = width;
    d.opa         = fo(opa);
    d.round_start = round;
    d.round_end   = round;
    lv_draw_line(layer, &d);
}

void polyline(const float *pts, int n, uint32_t color, int width, uint8_t opa, bool close)
{
    for (int i = 0; i + 1 < n; ++i) line(pts[2 * i], pts[2 * i + 1], pts[2 * i + 2], pts[2 * i + 3], color, width, opa);
    if (close && n > 2) line(pts[2 * (n - 1)], pts[2 * (n - 1) + 1], pts[0], pts[1], color, width, opa);
}
}  // namespace deck
