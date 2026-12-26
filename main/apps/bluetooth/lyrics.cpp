#include "lyrics.h"
#include "esp_system.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <new>

namespace now_playing {
static bool timestamp(char *p, uint32_t &ms)
{
    if (*p++ != '[' || *p < '0' || *p > '9') return false;
    const unsigned minutes = strtoul(p, &p, 10);
    if (*p++ != ':' || minutes > 999 || *p < '0' || *p > '9') return false;
    const unsigned seconds = strtoul(p, &p, 10);
    if (seconds >= 60) return false;
    ms = (minutes * 60 + seconds) * 1000;
    if (*p == '.' || *p == ':') {
        ++p;
        unsigned unit = 100;
        while (*p >= '0' && *p <= '9') {
            ms += (*p++ - '0') * unit;
            unit /= 10;
        }
    }
    return *p == ']';
}

void Lyrics::load(FILE *file)
{
    if (fseek(file, 0, SEEK_END)) return;
    long n = ftell(file);
    if (n <= 0 || n > 12288 || fseek(file, 0, SEEK_SET)) return;
    // Leave room for the decoder workspace, FatFs and transient SBC packets.
    if (esp_get_free_heap_size() < size_t(n) + 12288) return;
    data.reset(new (std::nothrow) char[n + 1]);
    if (!data || fread(data.get(), 1, n, file) != size_t(n)) return;
    data[n]     = 0;
    char *first = data.get();
    if (!strncmp(first, "\xef\xbb\xbf", 3)) first += 3;
    int limit = std::min<int>(256, std::count(first, data.get() + n, '['));
    if (!limit) return;
    cues.reset(new (std::nothrow) Cue[limit]);
    if (!cues) return;
    char *save = nullptr;
    for (char *line = strtok_r(first, "\r\n", &save); line && count < limit; line = strtok_r(nullptr, "\r\n", &save)) {
        if (!strncmp(line, "[offset:", 8)) offset = std::clamp<long>(strtol(line + 8, nullptr, 10), -60000, 60000);
        const int begin = count;
        uint32_t ms;
        while (count < limit && timestamp(line, ms)) {
            cues[count++].time = ms;
            line               = strchr(line, ']') + 1;
        }
        for (int i = begin; i < count; ++i) cues[i].text = line - data.get();
    }
    std::sort(cues.get(), cues.get() + count, [](Cue a, Cue b) { return a.time < b.time; });
}

int Lyrics::current(uint32_t position) const
{
    if (!count || position == UINT32_MAX) return -1;
    const auto end = std::upper_bound(cues.get(), cues.get() + count, int64_t(position) + offset,
                                      [](int64_t t, Cue c) { return t < c.time; });
    return int(end - cues.get()) - 1;
}
}  // namespace now_playing
