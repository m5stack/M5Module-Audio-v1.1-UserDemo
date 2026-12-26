#pragma once
#include <cstdint>

namespace music {
constexpr int fft_size = 256;
void fft(const int16_t *input, uint8_t (&levels)[32]);
}  // namespace music
