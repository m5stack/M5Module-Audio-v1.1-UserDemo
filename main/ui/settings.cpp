#include "ui/context.h"
#include "nvs.h"

namespace deck {
void draw_light_sheet()
{
    panel(pick("灯光设置", "Lighting"));
    const auto cfg = lights::preview();
    const int mode = cfg.mode;
    const bool off = mode == 3;
    for (int i = 0; i < 3; ++i) {
        const int x      = 222 + i * 27;
        const uint32_t c = lights::colors()[i];
        const int pulse  = mode < 2 ? int(3 * sinf(now_ms * .006f + i * 2)) : 0;
        const bool dark  = off || int(cfg.brightness) == 0;
        if (!dark) circle(x, 38, 12 + pulse, c, 24 + int(cfg.brightness) / 2);
        circle(x, 38, 7, dark ? 0x43424b : c, dark ? 255 : 115 + int(cfg.brightness) * 14 / 10);
    }
    tl(30, 81, ui_language::modes[mode].get(), FD26, W);
    if (!off) {
        char value[16];
        snprintf(value, sizeof(value), "%d%%", int(cfg.brightness));
        tl(30, 119, pick("亮度", "Brightness"), F13, W, 191);
        tr(288, 119, value, F13, W, 191);
        progress(30, 141, 258, int(cfg.brightness) * .01f);
    }
    if (ui.light_error || !lights::ok()) tr(290, 81, pick("保存失败", "Save failed"), F13, C_RED);
    controls({LV_SYMBOL_LEFT, off ? pick("上一项", "Previous") : pick("长按:调暗", "Hold: Dim")},
             {LV_SYMBOL_OK, cancel_hint()},
             {LV_SYMBOL_RIGHT, off ? pick("下一项", "Next") : pick("长按:调亮", "Hold: Brighter")});
}

void draw_pinout_alert()
{
    panel(pick("耳机标准", "Headset wiring"));
    if (ui.pinout_error) tr(289, 38, pick("设置失败", "Error"), F13, C_RED);
    choice(83, pick("CTIA 美标", "CTIA"), "L   R   GND   MIC", ui.pinout_choice == Headset::CTIA);
    choice(113, pick("OMTP 欧标", "OMTP"), "L   R   MIC   GND", ui.pinout_choice == Headset::OMTP);
    controls({LV_SYMBOL_LEFT, pick("美标", "CTIA")}, {LV_SYMBOL_OK, cancel_hint()},
             {LV_SYMBOL_RIGHT, pick("欧标", "OMTP")});
}

bool save_language(bool english)
{
    nvs_handle_t handle;
    if (nvs_open("audio_deck", NVS_READWRITE, &handle) != ESP_OK) return false;
    const bool saved = nvs_set_u8(handle, "english", english) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    if (saved) ui_language::english = english;
    return saved;
}
}  // namespace deck
