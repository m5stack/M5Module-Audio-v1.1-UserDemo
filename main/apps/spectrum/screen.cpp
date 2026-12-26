#include "ui/context.h"

namespace deck {
void draw_spectrum()
{
    const char *views[] = {pick("频谱分析", "Spectrum"), pick("波形", "Waveform"), pick("电平", "Levels")};
    header(views[sound.view], source_label(true), sound.active ? pick("已冻结", "Frozen") : pick("采样中", "Sampling"));
    if (sound.view == 0) {
        for (int i = 0; i < 32; ++i) {
            const float u = i / 31.f;
            const int h   = 4 + std::min(35, 35 * int(bands[i]) / 74);
            const int x   = 17 + 9 * i;
            rrect(x, 106 - h, 6, h, mixc(0x90eade, W, u), 3);
            rrect(x, 109, 6, h / 2, 0x90eade, 3, 110);
            rrect(x, 102 - h, 6, 2, W, 1, 190);
        }
        scale_labels("188 Hz", "12 kHz", "24 kHz");
    } else if (sound.view == 1) {
        draw_scope(16, 72, 306, 107, 33, 1.f / 32768, true);
        scale_labels("0 ms", "2.67 ms", "5.33 ms");
    } else {
        meters(true);
        scale_labels("-60 dB", "-24 dB", "0 dB");
    }
    controls({LV_SYMBOL_LEFT, source_hint()}, {sound.active ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE, menu_hint()},
             {LV_SYMBOL_RIGHT, pick("下一视图", "Next view")});
}
}  // namespace deck
