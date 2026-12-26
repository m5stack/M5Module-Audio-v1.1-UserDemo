#include "audio/signal.h"
#include <algorithm>
#include <cmath>

namespace local {
void tone(const Status &s, int16_t *samples, float &phase)
{
    const bool test = s.page == deck::Loop;
    float step      = (test ? 1000 : frequencies[s.frequency]) / float(deck_config::capture_rate_hz);
    for (int i = 0; i < frames; ++i) {
        float value = sinf(tau * phase);
        if (!test && s.view == 1) value = phase < .5f ? 1.f : -1.f;
        if (!test && s.view == 2) value = 4 * fabsf(phase - .5f) - 1;
        int16_t pcm        = lroundf(value * 2067);
        samples[2 * i]     = test && s.view == 2 ? 0 : pcm;
        samples[2 * i + 1] = test && s.view == 1 ? 0 : pcm;
        phase += step;
        if (phase >= 1) phase -= 1;
    }
}
}  // namespace local
