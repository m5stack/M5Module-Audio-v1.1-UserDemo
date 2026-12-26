#include "ui/context.h"

namespace deck {
void draw_rec()
{
    const bool recording = sound.recording && sound.active;
    const bool idle      = !sound.recording;
    header(pick("语音备忘录", "Voice Memos"), source_label(true),
           idle ? pick("待机", "Idle") : (recording ? pick("录音中", "Recording") : pick("已暂停", "Paused")));
    const int sec = int(sound.elapsed / 1000);
    char time[24], gain[24];
    snprintf(time, sizeof(time), "%02d:%02d.%d", sec / 60, sec % 60, int(sound.elapsed / 100) % 10);
    snprintf(gain, sizeof(gain), pick("增益 %+d dB", "Gain %+d dB"), sound.gain);
    tl(14, 81, time, FN34, W);
    tr(305, 81, gain, F15, W, 215);
    for (int i = 0; i < 58; ++i) {
        const float v = std::min(1.f, std::abs(float(sound.signal[i * 256 / 58])) / 16000.f);
        const int h   = idle ? 2 : 3 + int(v * 18);
        rrect(16 + i * 5, 126 - h, 3, 2 * h, recording ? 0xffac98 : W, 2, idle ? 120 : 245);
    }
    tl(14, 164, idle ? ui_language::message(sound.message) : sound.name, F13, W, 206);
    if (!idle) tr(305, 164, "WAV · 48 kHz", F13, W, 168);
    controls({LV_SYMBOL_MINUS, recording ? pick("降低增益", "Gain down") : source_hint()},
             {idle ? nullptr : (recording ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY),
              idle ? menu_hint() : pick("长按:保存", "Hold: Save")},
             {LV_SYMBOL_PLUS, pick("提高增益", "Gain up")});
}

void draw_confirm_alert()
{
    panel(pick("保存录音？", "Save recording?"));
    char filename[64];
    ellipsize(filename, sizeof(filename), sound.name, FD20, 258);
    tl(30, 83, filename, FD20, W);
    char detail[48];
    const int sec = int(sound.elapsed / 1000);
    snprintf(detail, sizeof(detail), "%02d:%02d  ·  WAV  ·  48 kHz", sec / 60, sec % 60);
    tl(30, 128, detail, F15, W, 187);
    controls({LV_SYMBOL_CLOSE, pick("取消", "Cancel")}, {LV_SYMBOL_SAVE, pick("保存", "Save")},
             {LV_SYMBOL_TRASH, pick("丢弃", "Discard")});
}
}  // namespace deck
