#include "ui/context.h"

namespace deck {
void ic_pause(int cx, int cy, float sz, uint32_t c, uint8_t opa = 255)
{
    const int bw = std::max(2, int(sz * 0.26f)), bh = int(sz * 0.86f);
    rrect(cx - int(sz * 0.32f), cy - bh / 2, bw, bh, c, bw / 2, opa);
    rrect(cx + int(sz * 0.32f) - bw, cy - bh / 2, bw, bh, c, bw / 2, opa);
}

void ic_skip(int cx, int cy, float sz, bool back, uint32_t c, uint8_t opa = 255)
{
    const float dir   = back ? 1.f : -1.f;
    const float bar_x = cx - dir * sz * 0.42f;
    rrect(int(bar_x) - 1, int(cy - sz * 0.36f), 2, int(sz * 0.72f), c, 1, opa);
    const float pts[] = {cx + dir * sz * 0.38f, cy - sz * 0.36f, cx - dir * sz * 0.08f, float(cy),
                         cx + dir * sz * 0.38f, cy + sz * 0.36f};
    polyline(pts, 3, c, 2, opa, true);
}

const lv_font_t *icons  = &lv_font_montserrat_16;
Action ctl_last[3]      = {{nullptr, nullptr}, {nullptr, nullptr}, {nullptr, nullptr}};
bool ctl_valid          = false;
Action ctl_burst_action = {nullptr, nullptr};
bool ctl_burst_valid    = false;

void action_icon(const Action &a, int index, int cx, int cy, float scale, uint32_t ink, uint8_t opa)
{
    const char *icon = a.symbol;
    if (!icon)
        circle(cx, cy, std::max(1, int(8.f * scale + 0.5f)), 0xe64048, opa);
    else if (!strcmp(icon, LV_SYMBOL_PREV) || !strcmp(icon, LV_SYMBOL_NEXT))
        ic_skip(cx, cy, 21.f * scale, index == 0, ink, opa);
    else if (!strcmp(icon, LV_SYMBOL_PAUSE))
        ic_pause(cx, cy, 17.f * scale, ink, opa);
    else
        tc(cx, cy, icon, icons, ink, opa);
}

void draw_controls(Action left, Action middle, Action right, int pressed, uint32_t held_ms)
{
    const Action actions[] = {left, middle, right};
    for (int i = 0; i < 3; ++i) ctl_last[i] = actions[i];
    ctl_valid = true;

    const bool shaking = pressed >= 0 && held_ms >= ctl_shake_ms && held_ms < ctl_shatter_ms;
    const float k      = shaking ? float(held_ms - ctl_shake_ms) / float(ctl_shatter_ms - ctl_shake_ms) : 0.f;
    const float amp    = shaking ? (0.6f + 4.6f * k) : 0.f;
    const float ph     = held_ms * 0.06f;
    const float ph2    = held_ms * 0.11f;
    const int sdx      = int(amp * (0.65f * sinf(ph) + 0.35f * sinf(ph2 + 1.3f)));
    const int sdy      = int(amp * (0.65f * cosf(ph * 1.1f) + 0.35f * sinf(ph2 * 0.9f + 0.4f)));

    for (int i = 0; i < 3; ++i) {
        const int x         = 54 + i * 106;
        const int y         = 201;
        const bool down     = pressed == i;
        const bool bursting = ui.burst && ui.burst_button == i && (now_ms - ui.burst_start) < ctl_burst_ms;
        const int inset     = down ? 1 : 0;
        const int dx        = down ? sdx : 0;
        const int dy        = down ? sdy + inset : 0;
        const uint32_t ink  = i == 1 ? C_BG : W;

        if (!bursting) {
            if (i == 1)
                circle(x + dx, y + dy, 19, W, down ? 175 : 255);
            else if (down)
                circle(x + dx, y + dy, 17, 0x05060a, 95);
            const uint8_t icon_opa = (down && i != 1) ? 155 : 255;
            action_icon(actions[i], i, x + dx, y + dy, 1.f, ink, icon_opa);
        }

        if (actions[i].label) {
            int lx = x, ly = 230;
            if (down && shaking) {
                lx += int(sdx * 0.6f);
                ly += int(sdy * 0.5f);
            }
            tc(lx, ly, actions[i].label, F11, W, 184);
        }
    }
}

const char *menu_hint()
{
    return pick("长按:菜单", "Hold: Home");
}
const char *source_hint()
{
    return pick("长按:声源", "Hold: Input");
}
const char *cancel_hint()
{
    return pick("长按:取消", "Hold: Cancel");
}

void progress(int x, int y, int width, float amount)
{
    rrect(x, y, width, 4, W, 2, 67);
    rrect(x, y, int(width * std::clamp(amount, 0.f, 1.f)), 4, W, 2);
}

namespace motion {
extern int selection_y;
}
void choice(int y, const char *label, const char *detail, bool selected)
{
    if (selected && motion::selection_y < 0) rrect(23, y - 15, 274, 30, W, 9, 36);
    const uint8_t alpha = selected ? 255 : 173;
    tl(33, y, label, F15, W, alpha);
    tr(259, y, detail, F11, W, alpha);
    if (selected) tc(279, y, LV_SYMBOL_OK, &lv_font_montserrat_14, W);
}

void controls(Action left, Action middle, Action right)
{
    draw_controls(left, middle, right, ui.pressed, ui.held_ms);
}

// Long-press release burst: flash, shrink/fade the icon and expand a ring.
// Drawn over the current screen so it remains visible even when the long-press
// action opens a sheet or switches page immediately.
void draw_burst()
{
    if (!ui.burst) return;
    const uint32_t t = now_ms - ui.burst_start;
    if (t >= ctl_burst_ms) return;
    const int i        = std::clamp(ui.burst_button, 0, 2);
    const int cx       = 54 + i * 106;
    const int cy       = 201 + 1;
    const Action icon  = ctl_burst_valid ? ctl_burst_action : Action{nullptr, nullptr};
    const uint32_t ink = i == 1 ? C_BG : W;

    const float u     = std::min(1.f, t / 95.f);
    const float alpha = std::max(0.f, 1.f - u);
    const float scale = 1.f - 0.88f * u;
    if (ctl_burst_valid) {
        if (i == 1) {
            const int r = std::max(1, int(19.f * scale + 0.5f));
            circle(cx, cy, r, W, uint8_t(175.f * alpha + 0.5f));
            const float ia = std::max(0.f, 1.f - t / 60.f);
            const bool vector =
                icon.symbol && (!strcmp(icon.symbol, LV_SYMBOL_PREV) || !strcmp(icon.symbol, LV_SYMBOL_NEXT) ||
                                !strcmp(icon.symbol, LV_SYMBOL_PAUSE));
            if (vector || !icon.symbol)
                action_icon(icon, i, cx, cy, scale, ink, uint8_t(255.f * ia + 0.5f));
            else
                tc(cx, cy, icon.symbol, icons, ink, uint8_t(255.f * ia + 0.5f));
        } else {
            action_icon(icon, i, cx, cy, scale, W, uint8_t(155.f * alpha + 0.5f));
        }
    }
    if (t < 40) circle(cx, cy, 5 + int((t / 40.f) * 3.f), W, uint8_t(220.f * (1.f - t / 40.f)));
    if (t < 140) {
        const float ru = std::min(1.f, t / 140.f);
        ring(cx, cy, int(19 + 18 * ru), W, std::max(1, int(2.f * (1.f - ru) + 0.5f)), uint8_t(210.f * (1.f - ru)));
    }
}

void remember_action(int index)
{
    ctl_burst_valid  = ctl_valid;
    ctl_burst_action = ctl_valid ? ctl_last[index] : Action{nullptr, nullptr};
}

void invalidate_controls(int i, bool wide)
{
    const int cx = 54 + i * 106;
    if (wide)
        invalidate(cx - 44, 158, 88, 82);
    else
        invalidate(cx - 32, 173, 64, 67);
}
}  // namespace deck
