#include "ui/context.h"

namespace deck {
void draw_monitor()
{
    header(pick("直通监听", "Monitor"), source_label(true),
           sound.active ? pick("监听中", "Active") : pick("已关闭", "Off"));
    meters(sound.active);
    char volume[24];
    snprintf(volume, sizeof(volume), pick("音量 %d", "Vol %d"), sound.volume);
    tl(14, 164, volume, F13, W, 213);
    progress(84, 162, 220, sound.volume * .01f);
    controls({LV_SYMBOL_MINUS, source_hint()}, {sound.active ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY, menu_hint()},
             {LV_SYMBOL_PLUS, pick("提高音量", "Volume up")});
}
}  // namespace deck
