#include "ui/context.h"
#include "esp_attr.h"
#include "esp_log.h"

namespace deck {
lv_font_t song_title, song_body, song_lyric;
const uint16_t *song_codes;

// Only the sorted codepoint index needs a permanent DROM mapping. Cache the
// packed glyphs used by scrolling text in the ESP32's unused RTC slow RAM.
struct CachedGlyph {
    uint16_t index, side;
    uint8_t bitmap[144];
};
RTC_NOINIT_ATTR CachedGlyph glyph_cache[48];
unsigned next_glyph;

// U+1F174 NEGATIVE SQUARED LATIN CAPITAL LETTER E lies outside the BMP
// stored in the song partition. Use a reserved glyph ID in all three faces.
constexpr uint32_t explicit_id = kSongGlyphs;

bool song_glyph(const lv_font_t *font, lv_font_glyph_dsc_t *glyph, uint32_t code, uint32_t)
{
    if (code == 0x1f174) {
        const int side   = font == &song_title ? 18 : font == &song_lyric ? 12 : 10;
        glyph->gid.index = explicit_id;
        glyph->adv_w     = side + 2;
        glyph->box_w = glyph->box_h = side;
        glyph->ofs_x                = 1;
        glyph->ofs_y                = 0;
        glyph->format               = LV_FONT_GLYPH_FORMAT_A8;
        return true;
    }
    if (!song_codes || code < 0x3000 || code > 0xff60) return false;
    const auto *end   = song_codes + kSongGlyphs;
    const auto *found = std::lower_bound(song_codes, end, code);
    if (found == end || *found != code) return false;
    const int size   = font == &song_title ? 24 : font == &song_lyric ? 16 : 14;
    glyph->gid.index = found - song_codes;
    glyph->adv_w     = size == 24 ? 25 : size;
    glyph->box_w = glyph->box_h = size;
    glyph->ofs_y                = size == 24 ? -3 : -2;
    glyph->format               = LV_FONT_GLYPH_FORMAT_A2;
    return true;
}

const void *song_bitmap(lv_font_glyph_dsc_t *glyph, lv_draw_buf_t *out)
{
    const unsigned size = glyph->box_w;
    const auto index    = glyph->gid.index;
    if (index == explicit_id) {
        const unsigned inset = size / 4, stroke = size / 8;
        for (unsigned y = 0; y < size; ++y) {
            auto *row           = out->data + y * out->header.stride;
            const unsigned edge = std::min(y, size - 1 - y);
            for (unsigned x = 0; x < size; ++x) {
                const bool letter = edge >= inset && x >= inset && x < size - inset &&
                                    (x < inset + stroke || edge < inset + stroke || edge >= (size - stroke) / 2);
                const unsigned corner = edge + std::min(x, size - 1 - x);
                row[x]                = letter ? 0 : corner == 0 ? 48 : corner == 1 ? 205 : 255;
            }
        }
        return out;
    }
    const uint8_t *src = nullptr;
    for (auto &cell : glyph_cache) {
        if (cell.side == size && cell.index == index) {
            src = cell.bitmap;
            break;
        }
    }
    if (!src) {
        auto &cell = glyph_cache[next_glyph++ % 48];
        cell.side  = 0;
        if (!assets::read_glyph(index, size, cell.bitmap)) return nullptr;
        cell.side  = size;
        cell.index = index;
        src        = cell.bitmap;
    }
    unsigned pos = 0;
    for (unsigned y = 0; y < size; ++y) {
        auto *row = out->data + y * out->header.stride;
        for (unsigned x = 0; x < size; ++x, ++pos) row[x] = ((src[pos / 4] >> (6 - 2 * (pos % 4))) & 3) * 85;
    }
    return out;
}

void init_song_fonts()
{
    song_codes = assets::song_font();
    for (auto &cell : glyph_cache) cell.side = 0;
    auto init_face = [](lv_font_t &face, const lv_font_t *latin, int height, int baseline) {
        face.line_height      = height;
        face.base_line        = baseline;
        face.get_glyph_dsc    = song_glyph;
        face.get_glyph_bitmap = song_bitmap;
        face.fallback         = latin;
    };
    static lv_font_t latin[3];
    latin[0] = *FD26;
    latin[1] = *F15;
    latin[2] = *F13;
    for (auto &font : latin) font.fallback = FCN;
    init_face(song_title, &latin[0], 30, 6);
    init_face(song_lyric, &latin[1], 20, 4);
    init_face(song_body, &latin[2], 18, 4);
    ESP_LOGI("deck", "Song font %u glyphs per face", song_codes ? unsigned(kSongGlyphs) : 0);
}
}  // namespace deck
