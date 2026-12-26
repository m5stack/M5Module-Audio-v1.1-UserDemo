#include "ui/context.h"

namespace deck {
void draw_radio()
{
    const bool connecting = strstr(sound.message, "Connecting") != nullptr;
    char label[64];
    snprintf(label, sizeof(label), pick("电台 %02d", "Station %02d"), sound.station + 1);
    app_title(3, pick("网络电台", "Radio"), label);
    tl(156, 110,
       sound.active ? pick("直播中", "Live")
                    : (connecting ? pick("正在连接…", "Connecting…") : pick("已停止", "Stopped")),
       F15, W);
    snprintf(label, sizeof(label), pick("音量 %d", "Vol %d"), sound.volume);
    tl(156, 133, label, F13, W, 174);
    ellipsize(label, sizeof(label), ui_language::message(sound.message), F13, 275);
    if (sound.active) eq_bars(14, 163, W, now_ms * .001f, true);
    tl(sound.active ? 33 : 14, 163, label, F13, W, 212);
    if (ui.volume)
        volume_panel(sound.volume);
    else
        controls({LV_SYMBOL_PREV, pick("长按:音量", "Hold: Volume")},
                 {sound.active ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY, menu_hint()},
                 {LV_SYMBOL_NEXT, pick("下一站", "Next station")});
}
}  // namespace deck
