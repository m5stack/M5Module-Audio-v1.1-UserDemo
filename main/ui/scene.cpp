#include "ui/context.h"

namespace deck {
void background()
{
    if (ui.menu || ui.intro) {
        menu_art::backdrop(layer, ui.backdrop.rgb);
        return;
    }
    lv_draw_image_dsc_t draw;
    lv_draw_image_dsc_init(&draw);
    draw.tile = 1;
    draw.src  = &menu_art::images[A_THEME_0 + ui.focus];
    lv_area_t bounds{0, 0, 319, 239};
    lv_draw_image(layer, &draw, &bounds);
}

void draw_asset_error()
{
    rrect(0, 0, 320, 240, C_BG);
    tc(160, 110, pick("UI 资源错误", "Invalid UI assets"), F15, C_RED);
    tc(160, 132, "idf.py flash", F11, W, 180);
}

void draw_scene()
{
    if (!assets::ok()) {
        draw_asset_error();
        return;
    }
    if (!ui.menu && !ui.intro && ui.page == Bluetooth && has_song()) {
        player_background();
    } else
        background();
    if (ui.language) {
        draw_language(ui.selected_en, ui.language_error);
        return;
    }
    if (ui.lighting) {
        draw_light_sheet();
        return;
    }
    if (ui.pinout) {
        draw_pinout_alert();
        return;
    }
    if (ui.choosing) {
        source_sheet::draw(ui.candidate);
        return;
    }
    if (!ui.menu && ui.page == Recorder && sound.confirm) {
        draw_confirm_alert();
        return;
    }
    if (ui.intro) {
        draw_splash();
        return;
    }
    if (ui.menu)
        draw_home();
    else {
        switch (ui.page) {
            case Bluetooth:
                draw_bt();
                break;
            case Recorder:
                draw_rec();
                break;
            case Player:
                draw_player();
                break;
            case Radio:
                draw_radio();
                break;
            case Spectrum:
                draw_spectrum();
                break;
            case Monitor:
                draw_monitor();
                break;
            case Generator:
                draw_generator();
                break;
            case Loop:
                draw_loop();
                break;
            default:
                draw_home();
                break;
        }
    }
}

void draw()
{
    draw_scene();
    draw_burst();
    motion::draw();
}

void draw_cb(lv_event_t *event)
{
    layer = lv_event_get_layer(event);
    draw();
    layer = nullptr;
}

void invalidate(int x, int y, int w, int h)
{
    if (!screen || w <= 0 || h <= 0) return;
    x            = std::max(0, x);
    y            = std::max(0, y);
    const int x2 = std::min(319, x + w - 1), y2 = std::min(239, y + h - 1);
    if (x > x2 || y > y2) return;
    lv_area_t a{x, y, x2, y2};
    lv_obj_invalidate_area(screen, &a);
}

void invalidate_all()
{
    if (screen) lv_obj_invalidate(screen);
}

void reveal(int button, bool closing)
{
    ui.burst          = false;
    ui.pressed        = -1;
    const bool player = !ui.menu && ui.page == Bluetooth && has_song();
    motion::reveal(button, closing, player ? track.tint : accent_home(ui.focus), lv_tick_get());
}

void invalidate_volume_panel()
{
    motion::adjust_volume(ui.page == Bluetooth ? bt.volume : sound.volume);
    invalidate(220, 62, 52, 32);  // value
}
}  // namespace deck
