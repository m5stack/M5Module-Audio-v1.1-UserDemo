#include "ui/context.h"

namespace deck {
void draw_generator()
{
    header(pick("信号发生", "Generator"), ui_language::waves[sound.view].get(),
           sound.active ? pick("输出中", "Active") : pick("已停止", "Stopped"));
    char freq[24];
    snprintf(freq, sizeof(freq), "%d Hz", local::frequencies[sound.frequency]);
    tl(14, 80, freq, FN34, W);
    tr(305, 80, "-24 dBFS", F13, W, 188);
    rrect(16, 136, 288, 1, W, 0, 55);
    draw_scope(16, 72, 306, 136, 29, 1.f / 2100, sound.active);
    controls({LV_SYMBOL_MINUS, pick("长按:波形", "Hold: Wave")},
             {sound.active ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY, menu_hint()},
             {LV_SYMBOL_PLUS, pick("长按:波形", "Hold: Wave")});
}
}  // namespace deck
