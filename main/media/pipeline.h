#pragma once
#include "media.h"
#include <cstdio>

// Private contracts for the single audio worker. Only one input or recorder
// can own the open file. close() tears down the decoder before the transport.
namespace media {
extern FILE *file;
bool fail(local::Status &s, const char *reason);
enum class TrackOpen { Ready, Invalid, Failed };
TrackOpen open_track(local::Status &s, const char *path);
void reset_browser();
void release_record_buffer();

bool prepare_buffer();
int decode(local::Status &s);
void describe_stream(local::Status &s, bool hls);
bool streaming();
int receive_stream(uint8_t *out, unsigned count, bool spare);
void close_stream();
bool connect_wifi(const char *ssid, const char *password);
}  // namespace media
