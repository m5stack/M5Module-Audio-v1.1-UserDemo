#pragma once
#include "deck_config.h"
#include <cstdint>

namespace media {
struct WavHeader {
    char riff[4]      = {'R', 'I', 'F', 'F'};
    uint32_t size     = 36;
    char wave[8]      = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    uint32_t fmt_size = 16;
    uint16_t format = 1, channels = 2;
    uint32_t rate = deck_config::capture_rate_hz, byte_rate = rate * 4;
    uint16_t align = 4, bits = 16;
    char data[4]    = {'d', 'a', 't', 'a'};
    uint32_t length = 0;
};
static_assert(sizeof(WavHeader) == 44);
}  // namespace media
