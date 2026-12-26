#include "audio/fft.h"
#include <cmath>
#include <algorithm>

namespace music {
void fft(const int16_t *input, uint8_t (&levels)[32])
{
    constexpr float tau = 6.283185307f;
    float re[fft_size], im[fft_size] = {};
    for (int i = 0, j = 0; i < fft_size; ++i) {
        float window = .5f - .5f * cosf(tau * i / fft_size);
        re[j]        = input[i] * window / 32768.f;
        int bit      = fft_size / 2;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
    }
    for (int span = 2; span <= fft_size; span *= 2) {
        const float c = cosf(tau / span), s = -sinf(tau / span);
        float wr = 1, wi = 0;
        for (int k = 0; k < span / 2; ++k) {
            for (int i = k; i < fft_size; i += span) {
                const int j      = i + span / 2;
                const float real = wr * re[j] - wi * im[j];
                const float imag = wr * im[j] + wi * re[j];
                re[j]            = re[i] - real;
                im[j]            = im[i] - imag;
                re[i] += real;
                im[i] += imag;
            }
            const float next = wr * c - wi * s;
            wi               = wr * s + wi * c;
            wr               = next;
        }
    }
    int bin = 1;
    for (int band = 0; band < 32; ++band) {
        const int end = std::min(128, 2 + band + (band + 1) * (band + 1) * 95 / 1024);
        float power   = 0;
        for (; bin < end; ++bin) power = std::max(power, re[bin] * re[bin] + im[bin] * im[bin]);
        const float db   = 10 * log10f(power / 4096.f + 1e-9f);
        const int height = std::clamp(int(db + 78), 0, 74);
        levels[band]     = std::max(height, levels[band] - 5);
    }
}
}  // namespace music
