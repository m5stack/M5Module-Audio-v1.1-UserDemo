#include "deck_config.h"
#include "ui/context.h"

namespace deck {
// A single flush per background visit leaves room for input between transfers.
// The RGB sample stays fixed until the last part of the screen is presented.
void finish_menu_color()
{
    constexpr int rows = 56;
    const int count    = std::min(rows, 240 - ui.backdrop_row);
    invalidate(0, ui.backdrop_row, 320, count);
    lv_refr_now(nullptr);
    ui.backdrop_row = (ui.backdrop_row + count) % 240;
}

void refresh_menu(uint32_t now)
{
    if (ui.slide.active()) {
        ui.backdrop.pause(now);
        const auto previous = ui.slide.opacity;
        ui.slide.advance(now);
        if (previous != ui.slide.opacity) {
            menu_art::invalidate_transition(screen);
            lv_refr_now(nullptr);
        }
        return;
    }

    if (ui.backdrop_row == 0 && !ui.backdrop.advance(now)) return;
    finish_menu_color();
}

int home_index(Page p)
{
    for (int i = 0; i < 8; ++i)
        if (kHome[i] == p) return i;
    return 0;
}

uint32_t accent_home(int i)
{
    return kAccents[std::clamp(i, 0, 7)];
}

uint32_t accent(Page p)
{
    return accent_home(home_index(p));
}

const char *standard(Headset mode)
{
    if (mode == Headset::CTIA) return "CTIA";
    if (mode == Headset::OMTP) return "OMTP";
    return "--";
}

const char *source_label(bool compact)
{
    if (sound.source_error) return pick("声源错误", "Input error");
    if (sound.source == Input::Headset)
        return compact ? (audio_out::headset() == Headset::OMTP ? pick("耳麦 OMTP", "Headset OMTP")
                                                                : pick("耳麦 CTIA", "Headset CTIA"))
                       : pick("耳麦", "Headset");
    if (sound.source == Input::LineMic) return pick("外接麦克风", "Line mic");
    return pick("线路输入", "Line in");
}

void home_text_for(int focus, const char *&status, const char *&detail)
{
    const auto &app = menu_art::apps[focus];
    status          = app.detail.get();
    detail          = "";
    switch (kHome[focus]) {
        case Bluetooth:
            // The menu keeps the last app page. Local profiles start Bluetooth only on entry.
            status = ui.page == Bluetooth ? bluetooth_state() : pick("按 B 打开蓝牙", "B for Bluetooth");
            detail = "A2DP · SBC";
            break;
        case Recorder:
            detail = pick("TF 卡录音", "Record to TF");
            break;
        case Player:
            detail = "WAV · MP3 · AAC · M4A";
            break;
        case Radio:
            detail = "TF / RADIO.TXT";
            break;
        case Spectrum:
            detail = "48 kHz · 16 bit";
            break;
        case Monitor:
            detail = standard(audio_out::headset());
            break;
        case Generator:
            detail = pick("正弦波 · 方波 · 三角波", "Sine · Square · Triangle");
            break;
        case Loop:
            detail = pick("1 kHz · 立体声", "1 kHz · Stereo");
            break;
        default:
            break;
    }
}

void home_text_block(int x, int focus)
{
    const auto &app = menu_art::apps[focus];
    tl(x, 21, deck_config::device_name, F13, W, 199);
    tl(x, 49, app.title.get(), FD26, W);
    tl(x, 75, app.subtitle.get(), F13, W, 176);
}

void draw_home()
{
    const auto &slide  = ui.slide;
    const uint8_t fade = ui.home_fade ? ui.home_fade_alpha : 255;
    menu_art::home_icon(layer, ui.focus, slide);
    if (layer->phy_clip_area.x2 < 144 && layer->phy_clip_area.y2 < 145) return;
    if (visible(156, 0, 164, 96)) {
        fade_opa = slide.active() ? slide.label_opacity() : fade;
        home_text_block(156, slide.label(ui.focus));
    }
    fade_opa = fade;
    if (visible(156, 96, 164, 49)) {
        const char *status = nullptr, *detail = nullptr;
        home_text_for(ui.focus, status, detail);
        tl(156, 110, status, F15, W);
        tl(156, 133, detail, F11, W, 171);
    }
    if (layer->phy_clip_area.y2 < 145) {
        fade_opa = 255;
        return;
    }
    menu_art::strip(layer, ui.focus, fade);
    controls({LV_SYMBOL_LEFT, pick("长按:灯光", "Hold: Lights")}, {LV_SYMBOL_OK, pick("长按:语言", "Hold: Language")},
             {LV_SYMBOL_RIGHT, pick("长按:耳机", "Hold: Headset")});
    fade_opa = 255;
}

// Regions of the home screen that are not the fixed top-left icon: right text
// column, icon strip and bottom button row. Kept disjoint and small enough
// for a single beam-chased flush each.
void invalidate_home_content()
{
    invalidate(154, 12, 166, 74);
    invalidate(154, 96, 166, 48);
    invalidate(8, 145, 304, 32);
    invalidate(20, 177, 280, 63);
}

void finish_home_fade()
{
    if (!ui.home_fade) return;
    ui.home_fade       = false;
    ui.home_fade_alpha = 255;
    invalidate_home_content();
}
}  // namespace deck
