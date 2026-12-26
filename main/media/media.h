#pragma once
#include "audio/local_audio.h"
#include <stddef.h>

namespace media {
bool mount();
bool mounted();
bool poll_card(local::Status &s);
bool begin_record(local::Status &s);
bool record(const int16_t *samples, size_t frames);
bool finish(bool save);
void browse(local::Status &s);
void player_key(local::Status &s, int key, bool held);
void end_preview(local::Status &s, const char *reason);
bool station(local::Status &s, int step, void (*on_connecting)());
void leave_radio();
constexpr int no_memory     = -2;
constexpr int network_error = -3;
// Returns decoded stereo frames, zero at EOF or a negative error code.
int read(local::Status &s, int16_t *samples, int capacity);
void close();
}  // namespace media
