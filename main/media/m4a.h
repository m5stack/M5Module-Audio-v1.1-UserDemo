#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>

// Seekable, single-track AAC-LC M4A. Stream stsz in small batches instead
// of allocating one entry for every frame in a long recording.
struct M4a {
    uint32_t offset = 0, limit = 0, table = 0, count = 0, fixed = 0, index = 0;
    uint8_t freq = 0, channels = 0, sizes[256];
    static uint32_t word(const uint8_t *p)
    {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (p[2] << 8) | p[3];
    }
    static bool fetch(FILE *f, uint32_t at, void *p, size_t n)
    {
        return !fseek(f, at, SEEK_SET) && fread(p, 1, n, f) == n;
    }
    bool parse(FILE *f, uint32_t &duration)
    {
        if (fseek(f, 0, SEEK_END)) return false;
        long end = ftell(f);
        if (end < 8) return false;
        uint8_t p[256];
        uint32_t at = 0, first = 0;
        for (int boxes = 0; at + 8 <= uint32_t(end) && boxes < 1024; ++boxes) {
            if (!fetch(f, at, p, 8)) return false;
            uint32_t n = word(p);
            if (!n) n = end - at;
            if (n < 8 || n > uint32_t(end) - at) return false;
            auto is = [&](const char *name) { return memcmp(p + 4, name, 4) == 0; };
            if (is("moov") || is("trak") || is("mdia") || is("minf") || is("stbl")) {
                at += 8;
                continue;
            }
            if (is("mdat")) {
                if (limit) return false;
                offset = at + 8;
                limit  = at + n;
            } else if (is("stco")) {
                if (first || n < 20 || !fetch(f, at + 12, p, 8) || !word(p)) return false;
                first = word(p + 4);
            } else if (is("stsz")) {
                if (count || n < 20 || !fetch(f, at + 12, p, 8)) return false;
                fixed = word(p);
                count = word(p + 4);
                if (!fixed && count > (n - 20) / 4) return false;
                table = at + 20;
            } else if (is("stsd")) {
                size_t len = n < sizeof(p) ? n : sizeof(p);
                if (len < 56 || !fetch(f, at, p, len) || memcmp(p + 20, "mp4a", 4)) return false;
                for (size_t i = 52; i + 3 < len; ++i) {
                    if (p[i] != 5) continue;
                    size_t j = i + 1;
                    while (j < len && p[j] == 0x80) ++j;
                    if (j + 2 >= len || p[j] < 2 || p[j] > 32 || (p[j + 1] >> 3) != 2) continue;
                    freq     = ((p[j + 1] & 7) << 1) | (p[j + 2] >> 7);
                    channels = (p[j + 2] >> 3) & 15;
                    break;
                }
            }
            at += n;
        }
        if (!count || !offset || first < offset || first >= limit || channels < 1 || channels > 2 || freq < 3 ||
            freq > 8)
            return false;
        // The first chunk can follow padding inside mdat. Use its stco offset.
        offset                     = first;
        constexpr unsigned rates[] = {48000, 44100, 32000, 24000, 22050, 16000};
        duration                   = uint64_t(count) * 1024000 / rates[freq - 3];
        return true;
    }
    int frame(FILE *f, uint8_t *p, size_t capacity)
    {
        if (index == count) return 0;
        if (!fixed && index % 64 == 0) {
            unsigned batch = count - index > 64 ? 64 : count - index;
            if (!fetch(f, table + 4 * index, sizes, 4 * batch)) return -1;
        }
        uint32_t size = fixed ? fixed : word(sizes + (index % 64) * 4);
        if (!size || size > capacity - 7 || size > limit - offset || !fetch(f, offset, p + 7, size)) return -1;
        offset += size;
        ++index;
        size += 7;
        p[0] = 0xff;
        p[1] = 0xf1;
        p[2] = 0x40 | (freq << 2);
        p[3] = (channels << 6) | (size >> 11);
        p[4] = size >> 3;
        p[5] = (size << 5) | 31;
        p[6] = 0xfc;
        return size;
    }
};
