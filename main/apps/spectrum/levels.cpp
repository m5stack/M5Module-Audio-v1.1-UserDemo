#include "audio/signal.h"
#include <algorithm>
#include <cmath>

namespace local {
void measure(Status &s, const int16_t *data, int count)
{
    s.peaks[0] = s.peaks[1] = 0;
    for (int i = 0; i < count; ++i) {
        int l = data[2 * i], r = data[2 * i + 1];
        s.signal[i] = (l + r) / 2;
        s.peaks[0]  = std::max(s.peaks[0], std::abs(l));
        s.peaks[1]  = std::max(s.peaks[1], std::abs(r));
    }
    std::fill(s.signal + count, s.signal + frames, 0);
}
}  // namespace local
