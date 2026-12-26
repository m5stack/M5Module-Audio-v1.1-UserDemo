#include "ui/context.h"
#include "esp_log.h"

namespace deck {
void invalidate_light_brightness()
{
    invalidate(24, 106, 270, 44);
}
void invalidate_light_labels()
{
    invalidate(20, 220, 280, 20);
}

void key(int index, bool held)
{
    if (local::resuming()) return;
    if (ui.intro) return;
    if (motion::active()) {
        const bool launching = motion::phase == motion::Phase::Launch;
        motion::cancel();
        if (launching) {
            enter_app();
            motion::cancel();
        }
        invalidate_all();
    }
    finish_home_fade();
    if (ui.menu && (held || index == 1)) ui.backdrop_row = 0;
    if (ui.slide.active() && (held || index == 1)) {
        ui.slide = {};
        menu_art::invalidate_transition(screen);
    }
    if (held) {
        ui.burst          = true;
        ui.burst_button   = index;
        ui.burst_start    = now_ms;
        ui.last_press_inv = now_ms;
        ui.pressed        = -1;
        ui.held_ms        = 0;
        remember_action(index);
    }
    int dir = index - 1;
    ESP_LOGI("deck", "key %c %s", 'A' + index, held ? "hold" : "tap");
    if (ui.language) {
        if (dir) {
            ui.selected_en = !ui.selected_en;
            motion::move_selection(ui.selected_en ? 79 : 120, ui.selected_en ? 120 : 79);
        } else if (held || ui.selected_en == ui_language::english || save_language(ui.selected_en)) {
            ui.language = false;
            reveal(1, true);
        } else {
            ui.language_error = true;
            invalidate(185, 20, 110, 35);
        }
        return;
    }
    if (ui.lighting) {
        if (dir) {
            if (held) invalidate_controls(index, true);
            const int old_mode = lights::preview().mode;
            const bool bright  = held && old_mode != lights::Off;
            lights::adjust(dir, bright);
            const int new_mode = lights::preview().mode;
            if (bright) {
                invalidate_light_brightness();
            } else if (new_mode != old_mode) {
                invalidate(24, 64, 270, 34);
                invalidate_light_brightness();
                if ((new_mode == lights::Off) != (old_mode == lights::Off)) invalidate_light_labels();
            }
            return;
        }
        if (held) {
            lights::cancel();
            ui.lighting = false;
            reveal(0, true);
            return;
        }
        if (lights::save()) {
            ui.lighting    = false;
            ui.light_error = false;
            reveal(0, true);
            return;
        }
        ui.light_error = true;
        invalidate(24, 64, 270, 34);
        return;
    }
    if (ui.menu && !ui.pinout && index == 0 && held) {
        lights::edit();
        ui.lighting = true;

        ui.light_error = false;
        reveal(0);
        return;
    }
    if (ui.pinout) {
        if (dir) {
            const auto old       = ui.pinout_choice;
            ui.pinout_choice     = dir < 0 ? Headset::CTIA : Headset::OMTP;
            const bool had_error = ui.pinout_error;
            ui.pinout_error      = false;
            if (had_error) invalidate(220, 22, 76, 28);
            motion::move_selection(old == Headset::CTIA ? 83 : 113, dir < 0 ? 83 : 113);
        } else if (held) {
            ui.pinout = false;
            reveal(2, true);
        } else {
            ui.pinout_error = audio_out::set_headset(ui.pinout_choice) != ESP_OK;
            ui.pinout       = ui.pinout_error;
            if (ui.pinout)
                invalidate(220, 22, 76, 28);
            else
                reveal(2, true);
        }
        return;
    }
    if (ui.menu && index == 2 && held) {
        auto cur         = audio_out::headset();
        ui.pinout_choice = cur == Headset::OMTP ? Headset::OMTP : Headset::CTIA;
        ui.pinout_error  = false;
        ui.pinout        = true;
        reveal(2);
        return;
    }
    if (ui.menu) {
        if (dir) {
            ui.slide.begin(ui.focus, lv_tick_get());
            invalidate(11 + ui.focus * 38, 145, 32, 32);
            ui.focus = (ui.focus + dir + menu_art::count) % menu_art::count;
            ui.backdrop.retarget(ui.focus, lv_tick_get());
            invalidate(11 + ui.focus * 38, 145, 32, 32);
            invalidate(154, 100, 166, 45);
        } else if (held) {
            ui.language       = true;
            ui.selected_en    = ui_language::english;
            ui.language_error = false;
            reveal();
        } else {
            ui.pressed = -1;
            motion::launch(ui.focus, lv_tick_get());
        }
        return;
    }
    if (ui.choosing) {
        if (dir) {
            const int old = ui.candidate;
            ui.candidate  = (ui.candidate + dir + int(Input::Count)) % int(Input::Count);
            source_sheet::select(old, ui.candidate);
        } else {
            if (!held) local::choose(static_cast<Input>(ui.candidate));
            ui.choosing = false;
            memset(bands, 0, sizeof(bands));
            reveal(0, true);
        }
        return;
    }
    const bool transport = (ui.page == Bluetooth && bt.remote) || (ui.page == Player && sound.browser.preview);
    if (ui.volume) {
        if (!dir) {
            ui.volume = false;
            reveal(0, true);
            return;
        }
        if (ui.page == Bluetooth) {
            music::control(index, false);
            bt = music::status();
        } else
            local::adjust_volume(ui.page, index);
        invalidate_volume_panel();
        return;
    }
    if (held && index == 0 && (transport || ui.page == Radio)) {
        ui.volume = true;
        reveal(0);
        return;
    }
    if (ui.page == Bluetooth && held && index == 2 && bt.state == music::State::Pairing && !bt.remote) {
        music::pair_again();
        return;
    }
    if (ui.page == Bluetooth && held && index == 2 && has_song()) {
        ui.lyrics = !ui.lyrics;
        set_track_text(true, true);
        ui.burst   = false;
        ui.pressed = -1;
        invalidate_all();
        return;
    }
    if (held && index == 2 && ui.page == Radio) {
        local::adjust_volume(Radio, index);
        return;
    }
    if (ui.page == Bluetooth && transport && dir && !held) {
        music::control(index, true);
        return;
    }
    if (sound.confirm) {
        local::key(index, held);
        return;
    }
    if (index == 0 && held && local::uses_mic(ui.page)) {
        if (ui.page == Recorder && sound.active) return;
        ui.candidate = int(sound.source);
        ui.choosing  = true;
        source_sheet::reset();
        reveal(0);
        return;
    }
    if (ui.page == Player && index == 1 && held && (sound.browser.preview || sound.browser.nested)) {
        local::key(index, true);
        return;
    }
    if (index == 1 && (held || (ui.page == Bluetooth && !bt.remote))) {
        if (ui.page == Recorder && sound.recording) {
            local::key(1, true);
        } else {
            if (ui.page != Bluetooth) local::select(Count);
            ui.menu     = true;
            ui.focus    = home_index(ui.page);
            ui.backdrop = menu_art::Background{kTints[ui.focus]};
            reveal(1, true);
        }
        return;
    }
    if (ui.page == Bluetooth) {
        const auto before = bt;
        music::control(index, held);
        bt = music::status();
        if (index == 1 && has_song() && before.remote && bt.output == before.output && bt.hz == before.hz)
            invalidate_controls(1);
        else if (bt.state != before.state || bt.output != before.output || bt.remote != before.remote ||
                 bt.hz != before.hz || bt.pairing != before.pairing)
            invalidate_all();
        else if (bt.volume != before.volume) {
            if (ui.volume)
                invalidate_volume_panel();
            else
                invalidate(225, 150, 85, 25);
        }
        return;
    }
    local::key(index, held);
}
}  // namespace deck
