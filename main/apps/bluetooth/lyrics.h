#pragma once
#include <cstdint>
#include <cstdio>
#include <memory>

namespace now_playing {
// Keep the original UTF-8 text once, with sorted timestamps pointing into it.
// Repeated tags on one line share the same offset. Seeking is a binary search.
struct Cue {
    uint32_t time;
    uint16_t text;
};
struct Lyrics {
    std::unique_ptr<char[]> data;
    std::unique_ptr<Cue[]> cues;
    int count = 0, offset = 0;
    void load(FILE *file);
    int current(uint32_t position) const;
};
}  // namespace now_playing
