#pragma once
#include "local_audio.h"
namespace local {
constexpr int frames = 256;
constexpr float tau  = 6.283185307f;
void measure(Status &s, const int16_t *data, int count);
void tone(const Status &s, int16_t *samples, float &phase);
void loop_result(Status &s, const int16_t *capture, uint64_t &total, float (&quadrature)[2][2]);
}  // namespace local
