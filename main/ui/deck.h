#pragma once
#include <stdint.h>

namespace deck {
// Page IDs are stored across profile restarts. Append new IDs before Count.
enum Page { Bluetooth, Recorder, Spectrum, Player, Radio, Monitor, Generator, Loop, Count };
void init(Page initial);
void boot_ready();
void key(int index, bool held);
void tick(uint32_t now, int pressed, uint32_t held_ms);
}  // namespace deck
