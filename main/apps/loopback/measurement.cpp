#include "audio/signal.h"
#include "esp_log.h"
#include <cstdio>
#include <algorithm>
#include <cmath>

namespace local {
void loop_result(Status &s, const int16_t *capture, uint64_t &total, float (&quadrature)[2][2])
{
    // Discard the first 0.5 s of ADC settling, then correlate two seconds at 1 kHz.
    for (int i = 0; i < frames; ++i, ++total) {
        if (total < (deck_config::capture_rate_hz / 2)) continue;
        float angle = tau * (total % deck_config::frames_per_ms) / deck_config::frames_per_ms;
        for (int ch = 0; ch < 2; ++ch) {
            quadrature[ch][0] += capture[2 * i + ch] * sinf(angle);
            quadrature[ch][1] += capture[2 * i + ch] * cosf(angle);
        }
    }
    s.elapsed = std::min<uint32_t>(2500, total / deck_config::frames_per_ms);
    if (s.elapsed < 2500) return;
    int db[2];
    for (int ch = 0; ch < 2; ++ch) {
        float peak = 2 * hypotf(quadrature[ch][0], quadrature[ch][1]) / (total - (deck_config::capture_rate_hz / 2));
        db[ch]     = lroundf(20 * log10f(std::max(peak / 32768.f, 0.00001f)));
    }
    s.active = false;
    snprintf(s.message, sizeof(s.message), "L %d   R %d dBFS", db[0], db[1]);
    ESP_LOGI("local", "loopback %s", s.message);
}
}  // namespace local
