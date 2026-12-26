#pragma once
#include <cstdint>

namespace deck {
void draw_splash();
void draw_home();
void draw_bt();
void draw_player();
void draw_rec();
void draw_radio();
void draw_spectrum();
void draw_monitor();
void draw_generator();
void draw_loop();
void draw_light_sheet();
void draw_pinout_alert();
void draw_confirm_alert();
void draw_language(bool selected_en, bool error);

bool has_song();
void set_track_text(bool song, bool lyrics);
void player_background();
void tick_bluetooth(uint32_t now);
const char *bluetooth_state();
int splash_icon_left(uint32_t ms);
int splash_ring_x(uint32_t ms);
void invalidate_home_content();
void finish_home_fade();
}  // namespace deck
