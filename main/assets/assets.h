// Generated resource layout. Keep in sync with assets.bin.
#pragma once
#include <cstdint>

namespace assets {
enum Id : uint16_t {
    A_ICON_130_0 = 0,
    A_ICON_130_1 = 1,
    A_ICON_130_2 = 2,
    A_ICON_130_3 = 3,
    A_ICON_130_4 = 4,
    A_ICON_130_5 = 5,
    A_ICON_130_6 = 6,
    A_ICON_130_7 = 7,
    A_ICON_26_0 = 8,
    A_ICON_26_1 = 9,
    A_ICON_26_2 = 10,
    A_ICON_26_3 = 11,
    A_ICON_26_4 = 12,
    A_ICON_26_5 = 13,
    A_ICON_26_6 = 14,
    A_ICON_26_7 = 15,
    A_ICON_38_0 = 16,
    A_ICON_38_1 = 17,
    A_ICON_38_2 = 18,
    A_ICON_38_3 = 19,
    A_ICON_38_4 = 20,
    A_ICON_38_5 = 21,
    A_ICON_38_6 = 22,
    A_ICON_38_7 = 23,
    A_ICON_32_0 = 24,
    A_ICON_32_1 = 25,
    A_ICON_32_2 = 26,
    A_ICON_32_3 = 27,
    A_ICON_32_4 = 28,
    A_ICON_32_5 = 29,
    A_ICON_32_6 = 30,
    A_ICON_32_7 = 31,
    A_THEME_0 = 32,
    A_THEME_1 = 33,
    A_THEME_2 = 34,
    A_THEME_3 = 35,
    A_THEME_4 = 36,
    A_THEME_5 = 37,
    A_THEME_6 = 38,
    A_THEME_7 = 39,
    A_COUNT
};

enum Group : uint8_t {
    G_COMMON = 0,
    G_COUNT
};

struct GroupInfo { uint32_t offset; uint32_t size; };
struct Info { uint32_t offset; uint16_t w, h, stride; uint8_t group; };
constexpr uint32_t kBlobSize = 7637718u;
constexpr uint32_t kBlobCrc32 = 0x7a005f96u;
constexpr uint32_t kSongFontOffset = 458752u, kSongGlyphs = 27718u;
inline constexpr GroupInfo kGroups[G_COUNT] = {
    {0u, 458752u}, // G_COMMON
};

inline constexpr Info kInfo[A_COUNT] = {
    {0u, 130, 130, 260, G_COMMON}, // A_ICON_130_0
    {33800u, 130, 130, 260, G_COMMON}, // A_ICON_130_1
    {67600u, 130, 130, 260, G_COMMON}, // A_ICON_130_2
    {101400u, 130, 130, 260, G_COMMON}, // A_ICON_130_3
    {135200u, 130, 130, 260, G_COMMON}, // A_ICON_130_4
    {169000u, 130, 130, 260, G_COMMON}, // A_ICON_130_5
    {202800u, 130, 130, 260, G_COMMON}, // A_ICON_130_6
    {236600u, 130, 130, 260, G_COMMON}, // A_ICON_130_7
    {270400u, 26, 26, 52, G_COMMON}, // A_ICON_26_0
    {271752u, 26, 26, 52, G_COMMON}, // A_ICON_26_1
    {273104u, 26, 26, 52, G_COMMON}, // A_ICON_26_2
    {274456u, 26, 26, 52, G_COMMON}, // A_ICON_26_3
    {275808u, 26, 26, 52, G_COMMON}, // A_ICON_26_4
    {277160u, 26, 26, 52, G_COMMON}, // A_ICON_26_5
    {278512u, 26, 26, 52, G_COMMON}, // A_ICON_26_6
    {279864u, 26, 26, 52, G_COMMON}, // A_ICON_26_7
    {281216u, 38, 38, 76, G_COMMON}, // A_ICON_38_0
    {284104u, 38, 38, 76, G_COMMON}, // A_ICON_38_1
    {286992u, 38, 38, 76, G_COMMON}, // A_ICON_38_2
    {289880u, 38, 38, 76, G_COMMON}, // A_ICON_38_3
    {292768u, 38, 38, 76, G_COMMON}, // A_ICON_38_4
    {295656u, 38, 38, 76, G_COMMON}, // A_ICON_38_5
    {298544u, 38, 38, 76, G_COMMON}, // A_ICON_38_6
    {301432u, 38, 38, 76, G_COMMON}, // A_ICON_38_7
    {304320u, 32, 32, 64, G_COMMON}, // A_ICON_32_0
    {306368u, 32, 32, 64, G_COMMON}, // A_ICON_32_1
    {308416u, 32, 32, 64, G_COMMON}, // A_ICON_32_2
    {310464u, 32, 32, 64, G_COMMON}, // A_ICON_32_3
    {312512u, 32, 32, 64, G_COMMON}, // A_ICON_32_4
    {314560u, 32, 32, 64, G_COMMON}, // A_ICON_32_5
    {316608u, 32, 32, 64, G_COMMON}, // A_ICON_32_6
    {318656u, 32, 32, 64, G_COMMON}, // A_ICON_32_7
    {320704u, 32, 240, 64, G_COMMON}, // A_THEME_0
    {336064u, 32, 240, 64, G_COMMON}, // A_THEME_1
    {351424u, 32, 240, 64, G_COMMON}, // A_THEME_2
    {366784u, 32, 240, 64, G_COMMON}, // A_THEME_3
    {382144u, 32, 240, 64, G_COMMON}, // A_THEME_4
    {397504u, 32, 240, 64, G_COMMON}, // A_THEME_5
    {412864u, 32, 240, 64, G_COMMON}, // A_THEME_6
    {428224u, 32, 240, 64, G_COMMON}, // A_THEME_7
};
inline constexpr uint32_t kTints[] = {0x205b99, 0x372e86, 0xa7511f, 0x663a9e, 0x0e6650, 0xa52c48, 0x9c5a16, 0x7a2466};
inline constexpr uint32_t kAccents[] = {0x48baff, 0x8a86ff, 0xffa45c, 0xc58cff, 0x4fd39a, 0xff7d7a, 0xffc45c, 0xe06be8};
} // namespace assets
