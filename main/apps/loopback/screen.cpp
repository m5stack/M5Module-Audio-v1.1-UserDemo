#include "ui/context.h"

namespace deck {
void draw_loop()
{
    header(pick("回环测试", "Loopback"), ui_language::channels[sound.view].get(), "DAC → ADC");
    const bool done = !sound.active && strstr(sound.message, "dBFS");
    const float p   = sound.active ? std::min(1.f, sound.elapsed / 2500.f) : (done ? 1.f : 0.f);
    const int x = 72, y = 116;
    ring(x, y, 44, W, 5, 45);
    if (p >= 1)
        ring(x, y, 44, W, 5);
    else if (p > 0)
        arc(x, y, 44, 270, 270 + 360 * p, 5, W);
    if (done)
        tc(x, y, LV_SYMBOL_OK, &lv_font_montserrat_24, W);
    else {
        char value[16];
        snprintf(value, sizeof(value), "%d%%", int(100 * p));
        tc(x, y, value, FD20, W);
    }
    tl(143, 90,
       done ? pick("测试完成", "Complete") : (sound.active ? pick("测试中", "Testing") : pick("准备就绪", "Ready")),
       FD26, W);
    tl(143, 122, done ? sound.message : "1 kHz · 2.5 s", F13, W, 213);
    tl(143, 146, "48 kHz · 16 bit", F13, W, 162);
    controls({LV_SYMBOL_LEFT, pick("上一声道", "Prev channel")},
             {sound.active ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY, menu_hint()},
             {LV_SYMBOL_RIGHT, pick("下一声道", "Next channel")});
}
}  // namespace deck
