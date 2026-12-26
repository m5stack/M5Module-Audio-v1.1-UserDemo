#pragma once
#include "apps/bluetooth/bt_music.h"
#include "audio/local_audio.h"

namespace lights {
enum Mode : uint8_t { Follow, Gradient, Solid, Off, ModeCount };
struct Config {
    Mode mode          = Follow;
    uint8_t brightness = 25;
};
void init();
void edit();
void adjust(int direction, bool brightness);
void cancel();
bool save();
bool ok();
Config preview();
const audio_out::Pixels &colors();
void intro(uint32_t elapsed);
bool demo(uint32_t now);
void menu(uint32_t now, uint32_t accent);
void bluetooth(uint32_t now, music::State state, const uint8_t *bands);
void audio(uint32_t now, const local::Status &s, const uint8_t *bands, uint32_t accent);
}  // namespace lights
