#pragma once
#include "deck.h"
#include "assets/asset_store.h"
#include "board/audio_out.h"
#include "apps/bluetooth/bt_music.h"
#include "board/lights.h"
#include "audio/local_audio.h"
#include "lvgl.h"
#include "ui/shared/menu_art.h"
#include "apps/bluetooth/now_playing.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "ui/draw.h"
#include "ui/pages.h"

namespace deck {
using namespace assets;

using audio_out::Headset;
using audio_out::Input;
using local::Kind;
using ui_language::pick;

constexpr Page kHome[8] = {Bluetooth, Recorder, Player, Radio, Spectrum, Monitor, Generator, Loop};
struct Ui {
    Page page  = Bluetooth;
    int focus  = 0;
    bool intro = false, ready = false;
    uint32_t intro_start = 0, intro_ms = 0;
    bool home_fade           = false;
    uint32_t home_fade_start = 0;
    uint8_t home_fade_alpha  = 255;
    bool burst               = false;
    int burst_button         = 0;
    uint32_t burst_start     = 0;
    uint32_t last_press_inv  = 0;
    menu_art::Transition slide;
    menu_art::Background backdrop;
    int backdrop_row = 0;
    int splash_icon = 95, splash_ring = 160;
    bool menu     = false;
    bool lighting = false, light_error = false;
    bool pinout = false, pinout_error = false;
    Headset pinout_choice = Headset::CTIA;
    bool choosing         = false;
    int candidate         = 0;
    int pressed           = -1;
    int frame             = -1;
    uint32_t held_ms      = 0;
    int last_tenths       = -1;
    bool volume           = false;
    bool lyrics           = false;
    bool language = false, selected_en = false, language_error = false;
};

// LVGL and these snapshots belong exclusively to the display task.
extern Ui ui;
extern local::Status sound;
extern music::Status bt;
extern now_playing::View track;
extern uint8_t bands[32];
extern lv_obj_t *screen;
extern uint32_t now_ms, last_tick;
constexpr uint32_t home_fade_ms = 280;
int home_index(Page p);
uint32_t accent_home(int i);
uint32_t accent(Page p);
const char *standard(Headset mode);
const char *source_label(bool compact);

void init_song_fonts();
void draw_cb(lv_event_t *event);
void draw_burst();
void remember_action(int index);
void invalidate(int x, int y, int w, int h);
void invalidate_all();
void invalidate_controls(int i, bool wide = false);
void invalidate_volume_panel();
void reveal(int button = 1, bool closing = false);
void enter_app();
void tick_local(uint32_t now);
void refresh_menu(uint32_t now);
void finish_menu_color();
bool save_language(bool english);
namespace motion {
enum class Phase { Idle, Launch, Reveal };
extern Phase phase;
extern int frame, selection_y;
bool active();
void cancel();
void launch(int focus, uint32_t now);
void reveal(int button, bool closing, uint32_t color, uint32_t now);
void move_selection(int from, int to);
void adjust_volume(int value);
float volume_fraction(int value);
bool advance(uint32_t now);
void draw();
}  // namespace motion

namespace source_sheet {
void reset();
void select(int old, int current);
void tick(uint32_t now, int current);
void draw(int input);
}  // namespace source_sheet
}  // namespace deck
