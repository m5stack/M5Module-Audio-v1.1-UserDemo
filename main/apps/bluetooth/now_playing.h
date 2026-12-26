#pragma once

#include "esp_avrc_api.h"
#include <stdint.h>

namespace now_playing {
constexpr int side = 80;
struct Song {
    char title[192] = {}, artist[192] = {}, album[96] = {};
};
struct View {
    Song song;
    uint32_t position = 0, duration = 0;
    bool timed = false, lyrics = false, live = false;
    char lines[3][192]    = {};
    uint32_t tint         = 0x485a74;  // Blue-grey background for the vinyl placeholder.
    const uint16_t *cover = nullptr;
};
// The UI lends one RGB565 buffer to the decoder. A returned cover stays
// immutable until the next snapshot, including all LVGL partial flushes.
void start(uint16_t *pixels);
bool stop();
// Valid only between successful stop() and the next start().
void *local_scratch();
void reserve_local(uint16_t *buffer);
bool playing(bool streaming);
void request_playback(bool play, uint8_t label);
void cancel_playback(uint8_t label);
void event(esp_avrc_ct_cb_event_t id, const esp_avrc_ct_cb_param_t &p);
View snapshot();
}  // namespace now_playing
