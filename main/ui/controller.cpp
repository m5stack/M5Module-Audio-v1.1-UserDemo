#include "ui/context.h"
#include "esp_log.h"
#include "nvs.h"
LV_FONT_DECLARE(deck_cn);  // full Source Han Sans 14: dynamic UTF-8 (file names)
LV_FONT_DECLARE(ui_disp20);
LV_FONT_DECLARE(ui_title15);
LV_FONT_DECLARE(ui_body13);
LV_FONT_DECLARE(ui_small11);
LV_FONT_DECLARE(ui_disp26);
LV_FONT_DECLARE(ui_num34);

namespace deck {
const lv_font_t *FD26 = &ui_disp26, *FD20 = &ui_disp20, *F15 = &ui_title15, *F13 = &ui_body13, *F11 = &ui_small11,
                *FN34 = &ui_num34;
lv_font_t cn_dyn;                // compact copy of deck_cn (line_height 20)
const lv_font_t *FCN = &cn_dyn;  // dynamic UTF-8 text
bool cn_ready        = false;
Ui ui;
local::Status sound;
music::Status bt;
now_playing::View track;
uint8_t bands[32];
lv_obj_t *screen;
lv_layer_t *layer;
uint32_t now_ms    = 0;
uint32_t last_tick = 0;

void init(Page initial)
{
    ui = Ui{};
    if (!cn_ready) {
        cn_dyn             = deck_cn;
        const int dh       = int(cn_dyn.line_height) - 20;
        cn_dyn.line_height = 20;
        cn_dyn.base_line   = uint16_t(int(deck_cn.base_line) - dh);
        cn_ready           = true;
    }
    ui.intro    = initial == Count;
    ui.page     = ui.intro ? Bluetooth : initial;
    ui.focus    = home_index(ui.page);
    ui.backdrop = menu_art::Background{kTints[ui.focus]};
    if (ui.page != Bluetooth) local::select(ui.page);
    lights::init();
    nvs_handle_t preferences;
    if (nvs_open("audio_deck", NVS_READONLY, &preferences) == ESP_OK) {
        uint8_t value = 0;
        if (nvs_get_u8(preferences, "english", &value) == ESP_OK) ui_language::english = value == 1;
        nvs_close(preferences);
    }
    const bool mounted = assets::mount(initial != Count);
    if (mounted) menu_art::init(assets::data());
    init_song_fonts();
    ui.intro_start = lv_tick_get();
    now_ms         = ui.intro_start;
    last_tick      = ui.intro_start;
    bt             = music::status();
    sound          = local::status();
    if (!ui.intro && ui.page == Bluetooth) {
        track = now_playing::snapshot();
        set_track_text(true, true);
    }

    screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(C_BG), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_event_cb(screen, draw_cb, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_invalidate(screen);
    if (mounted && !ui.intro) {
        // A profile switch restarts the ESP32. Restore the selected tile on
        // the first backlit frame before revealing the resumed application.
        ui.menu = true;
        lv_refr_now(nullptr);
        ui.menu = false;
        reveal();
    }
    ESP_LOGI("deck", "UI start intro=%d page=%d assets=%d lang=%s", ui.intro, int(ui.page), mounted,
             ui_language::english ? "en" : "zh-CN");
}

void boot_ready()
{
    ui.ready = true;
}

void enter_app()
{
    const Page target = kHome[std::clamp(ui.focus, 0, 7)];
    ui.page           = target;
    ui.menu           = false;
    local::select(target);
    if (target == Bluetooth) {
        bt        = music::status();
        track     = now_playing::snapshot();
        ui.lyrics = false;
        set_track_text(true, true);
    }
    sound = local::Status{};
    if (target == Recorder) strcpy(sound.message, "TF ...");
    memset(bands, 0, sizeof(bands));
    ui.last_tenths = -1;
    reveal();
}

void tick(uint32_t now, int pressed, uint32_t held_ms)
{
    now_ms               = now;
    const bool menu_busy = ui.menu && (pressed >= 0 || ui.pressed >= 0 || ui.burst || ui.language || ui.lighting ||
                                       ui.pinout || motion::active());
    if (menu_busy) ui.backdrop.pause(now);
    if (motion::active()) {
        if (motion::phase == motion::Phase::Reveal && motion::frame == 0 && !ui.menu && ui.page != Bluetooth &&
            sound.page == Count) {
            const auto current = local::status();
            if (current.page == ui.page) sound = current;
        }
        if (motion::advance(now)) enter_app();
        return;
    }
    if (ui.intro) {
        if (now - last_tick < 33) return;
        last_tick   = now;
        ui.intro_ms = now - ui.intro_start;
        if (ui.intro_ms >= boot_ms && ui.ready) {
            ui.intro = false;
            ui.menu  = true;
            ui.focus = 0;
            // The splash ends with the icon docked at (12,12), the ring hidden
            // behind it and the titles faded to zero. Keep the icon as is and
            // fade in the remaining home elements locally.
            ui.home_fade       = true;
            ui.home_fade_start = now;
            ui.home_fade_alpha = 0;
            invalidate_home_content();
            ESP_LOGI("deck", "Intro complete %lu ms -> home", (unsigned long)ui.intro_ms);
        } else {
            lights::intro(ui.intro_ms);
            const int left = splash_icon_left(ui.intro_ms);
            const int rx   = splash_ring_x(ui.intro_ms);
            if (left != ui.splash_icon) {
                invalidate(std::min(left, ui.splash_icon), 12, 130 + std::abs(left - ui.splash_icon), 130);
                ui.splash_icon = left;
            }
            if (rx != ui.splash_ring) {
                invalidate(std::min(rx, ui.splash_ring) - 65, 12, 131 + std::abs(rx - ui.splash_ring), 130);
                ui.splash_ring = rx;
            }
            if (ui.intro_ms >= 1260) invalidate(64, 149, 192, 56);
            invalidate(100, 214, 120, 8);
        }
        return;
    }

    if (ui.home_fade) {
        if (now - last_tick < 30) return;
        last_tick              = now;
        const uint32_t elapsed = now - ui.home_fade_start;
        if (elapsed >= home_fade_ms) {
            ui.home_fade       = false;
            ui.home_fade_alpha = 255;
        } else {
            const float t      = float(elapsed) / float(home_fade_ms);
            ui.home_fade_alpha = uint8_t(255.f * t * t * (3.f - 2.f * t) + 0.5f);
        }
        invalidate_home_content();
        if (ui.home_fade) return;
    }

    // Key press feedback: darken+inset press, growing shake from 200 ms, and
    // the 150 ms pop burst after the 800 ms long-press trigger.
    if (ui.burst) {
        if (now - ui.burst_start >= ctl_burst_ms) {
            ui.burst = false;
            invalidate_controls(ui.burst_button, true);
        } else if (now - ui.last_press_inv >= 20) {
            ui.last_press_inv = now;
            invalidate_controls(ui.burst_button, true);
        }
    }
    bool key_frame = pressed != ui.pressed;
    if (key_frame) {
        if (ui.pressed >= 0) invalidate_controls(ui.pressed);
        ui.pressed        = pressed;
        ui.held_ms        = pressed < 0 ? 0 : std::min<uint32_t>(held_ms, ctl_shatter_ms);
        ui.last_press_inv = now;
        if (pressed >= 0) invalidate_controls(pressed);
    } else if (pressed >= 0) {
        ui.held_ms = std::min<uint32_t>(held_ms, ctl_shatter_ms);
        if (held_ms >= ctl_shake_ms && held_ms < ctl_shatter_ms && now - ui.last_press_inv >= 20) {
            ui.last_press_inv = now;
            invalidate_controls(pressed);
            key_frame = true;
        }
    }
    if (ui.menu && !ui.language && !ui.lighting && !ui.pinout) {
        if (key_frame) {
            lv_refr_now(nullptr);
            return;
        }
        if (menu_busy) {
            // Once the pressed key is visible, finish only the already latched
            // color during the quiet interval before the shake animation.
            if (pressed >= 0 && held_ms < ctl_shake_ms - 32 && ui.backdrop_row && !ui.slide.active())
                finish_menu_color();
            return;
        }
        refresh_menu(now);
        if (ui.slide.active() || ui.backdrop_row) return;
    }
    if (now - last_tick < 33) return;
    last_tick = now;

    if (ui.language) return;
    if (ui.lighting) {
        if (lights::demo(now)) invalidate(204, 21, 92, 34);
        return;
    }
    if (ui.menu) {
        if (ui.focus == 0 && !ui.pinout) {
            const auto next = music::status();
            if (next.state != bt.state || next.output != bt.output || next.pairing != bt.pairing)
                invalidate(153, 96, 160, 30);
            bt = next;
        }
        lights::menu(now, accent_home(ui.focus));
        return;
    }
    if (ui.choosing) {
        source_sheet::tick(now, ui.candidate);
        return;
    }

    if (ui.page == Bluetooth)
        tick_bluetooth(now);
    else
        tick_local(now);
}
}  // namespace deck
