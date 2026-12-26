#include "deck_config.h"
#include "ui/context.h"

namespace deck {
void draw_preview()
{
    const auto &b      = sound.browser;
    const char *format = local::audio_label(b.current().kind);
    draw_art(12, 12, 130, nullptr);
    tl(156, 21, deck_config::device_name, F13, W, 199);
    tl(156, 49, pick("TF 音乐", "TF Music"), FD26, W);
    tl(156, 75, sound.active ? pick("正在播放", "Playing") : pick("已暂停", "Paused"), F13, W, 176);
    char label[96];
    ellipsize(label, sizeof(label), b.current().label, FCN, 150);
    tl(156, 108, label, FCN, W);
    snprintf(label, sizeof(label), "%s · %lu Hz", format ? format : "", (unsigned long)sound.rate);
    tl(156, 133, label, F11, W, 190);
    progress(14, 154, 292, sound.duration ? float(sound.elapsed) / sound.duration : 0.f);
    auto stamp = [](char *value, uint32_t ms) {
        snprintf(value, 16, "%u:%02u", unsigned(ms / 60000), unsigned(ms / 1000 % 60));
    };
    stamp(label, sound.elapsed);
    tl(14, 169, label, F11, W, 194);
    stamp(label, sound.duration);
    tr(306, 169, sound.duration ? label : "--:--", F11, W, 194);
    if (ui.volume)
        volume_panel(sound.volume);
    else
        playback_controls(sound.active, pick("长按:列表", "Hold: Files"));
}

void draw_player()
{
    const auto &b = sound.browser;
    if (b.preview) {
        draw_preview();
        return;
    }
    char info[96];
    if (!b.count) {
        app_title(2, menu_art::apps[2].title.get(), menu_art::apps[2].subtitle.get());
        const char *empty = b.nested ? pick("文件夹为空", "Empty folder") : pick("未找到音频", "No audio found");
        if (!strcmp(sound.message, "TF unavailable") || !strcmp(sound.message, "Insert FAT32 TF card"))
            empty = pick("TF 卡不可用", "TF unavailable");
        tl(156, 108, sound.page == Count ? "TF ..." : empty, F15, W);
        ellipsize(info, sizeof(info), ui_language::message(sound.message), F11, 149);
        tl(156, 133, info, F11, W, 196);
        controls({LV_SYMBOL_UP, nullptr}, {LV_SYMBOL_REFRESH, b.nested ? pick("长按:返回", "Hold: Back") : menu_hint()},
                 {LV_SYMBOL_DOWN, nullptr});
        return;
    }
    ellipsize(info, sizeof(info), b.nested ? b.folder : pick("TF 卡", "TF card"), FCN, 206);
    tl(14, 18, info, FCN, W);
    snprintf(info, sizeof(info), "%d / %d", b.cursor + 1, b.count);
    tr(306, 18, info, F13, W, 188);
    for (int i = 0; i < local::Browser::rows; ++i) {
        const auto &item = b.items[i];
        if (!item.label[0]) break;
        const bool selected = i == b.row();
        const int y         = 47 + 31 * i;
        if (selected) rrect(9, y - 15, 302, 30, W, 9, 42);
        const bool audio = local::audio_label(item.kind) != nullptr;
        const char *icon = audio ? LV_SYMBOL_AUDIO : (item.kind == Kind::Folder ? LV_SYMBOL_DIRECTORY : LV_SYMBOL_FILE);
        tc(27, y, icon, icons, W, 210);
        ellipsize(info, sizeof(info), item.label, FCN, 245);
        tl(47, y, info, FCN, W, selected ? 255 : 187);
        if (selected) tc(294, y, audio ? LV_SYMBOL_PLAY : LV_SYMBOL_RIGHT, &lv_font_montserrat_12, W);
    }
    ellipsize(info, sizeof(info), ui_language::message(sound.message), F11, 290);
    tl(14, 168, info, F11, W, 196);
    const bool multi = b.count > local::Browser::rows;
    controls({LV_SYMBOL_UP, multi ? pick("长按:上页", "Hold: Page up") : pick("上一项", "Previous")},
             {LV_SYMBOL_OK, b.nested ? pick("长按:返回", "Hold: Back") : menu_hint()},
             {LV_SYMBOL_DOWN, multi ? pick("长按:下页", "Hold: Page down") : pick("下一项", "Next")});
}
}  // namespace deck
