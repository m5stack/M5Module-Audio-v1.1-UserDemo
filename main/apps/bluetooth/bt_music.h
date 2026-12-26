#pragma once
#include "deck_config.h"
#include "audio/fft.h"
#include <stdint.h>

namespace music {
using deck_config::device_name;
enum class State { Error, Pairing, Connected, Playing };
enum class Pairing : uint8_t { Waiting, Connecting, Resetting, Ready, Failed };
struct Status {
    State state;
    bool output, remote;
    Pairing pairing;
    int volume;
    uint32_t hz;
};
void init(bool output_ready, bool resume = false);
void service_reconnect(uint32_t now);
bool shutdown();
void release_ble();
Status status();
// Available while waiting for a phone. A live link always keeps its bond.
void pair_again();
void control(int button, bool held);
void spectrum(uint8_t (&levels)[32]);
void report();
}  // namespace music
