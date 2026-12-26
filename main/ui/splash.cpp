#include "ui/context.h"

namespace deck {
// Splash schedule (ms). Only one object moves per phase so every frame's
// dirty rectangle stays inside one LVGL chunk and one beam-chased write:
// first the icon leaves the ring, then the ring docks behind the icon, then
// the icon finishes at its home position (12,12).
int splash_icon_left(uint32_t ms)
{
    if (ms < 227) return 95;
    if (ms < 927) {
        const float t = std::clamp((ms - 227) / 700.f, 0.f, 1.f);
        return 95 - int(48.f * t * (2.f - t));
    }
    if (ms < 1520) return 47;
    const float t = std::clamp((ms - 1520) / 180.f, 0.f, 1.f);
    return 47 - int(35.f * t + 0.5f);
}

int splash_ring_x(uint32_t ms)
{
    if (ms < 1260) return 160;
    if (ms < 1520) {
        // Tuck the ring under the waiting icon (left = 47, so its left edge
        // stays at x >= 48 and never peeks out on the icon's left side).
        const float t = std::clamp((ms - 1260) / 260.f, 0.f, 1.f);
        return 160 - int(48.f * t + 0.5f);
    }
    // Follow the icon's final move so the ring stays centred behind it.
    return splash_icon_left(ms) + 65;
}

float splash_text_fade(uint32_t ms)
{
    if (ms <= 1260) return 0.f;
    return std::clamp((ms - 1260) / 440.f, 0.f, 1.f);
}

void draw_splash()
{
    const float p    = std::clamp(ui.intro_ms / float(boot_ms), 0.f, 1.f);
    const float fade = splash_text_fade(ui.intro_ms);
    const int y      = 12;
    const int left   = splash_icon_left(ui.intro_ms);
    const int x      = splash_ring_x(ui.intro_ms);
    const int cy     = y + 65;
    circle(x, cy, 64, 0x15111c);
    for (int r = 26; r < 64; r += 5) ring(x, cy, r, W, 1, 30);
    circle(x, cy, 21, 0x428fe2);
    circle(x, cy, 4, C_BG);
    menu_art::icon(layer, A_ICON_130_0, 0, left, y);
    tc(160, 166, "Audio Deck", FD26, W, uint8_t(255 * (1 - fade)));
    tc(160, 192, "M5Stack  ·  Module Audio V1.1", F13, W, uint8_t(180 * (1 - fade)));
    progress(101, 216, 118, p);
}
}  // namespace deck
