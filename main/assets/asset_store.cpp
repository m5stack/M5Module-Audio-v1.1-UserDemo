#include "asset_store.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_attr.h"
#include "esp_rom_crc.h"
#include <cstring>

namespace assets {
namespace {
constexpr const char *kTag                  = "assets";
const esp_partition_t *g_part               = nullptr;
const uint8_t *g_common                     = nullptr;
esp_partition_mmap_handle_t g_common_handle = 0;
RTC_NOINIT_ATTR uint32_t verified_crc;

// The full blob exceeds the ESP32 data mapping window. Release each window
// before mapping the next one so the glyph index and icons can stay resident.
bool verify_blob()
{
    constexpr uint32_t window = 512 * 1024;
    uint32_t crc              = 0;
    for (uint32_t offset = 0; offset < kBlobSize; offset += window) {
        const uint32_t remaining = kBlobSize - offset;
        const uint32_t length    = remaining < window ? remaining : window;
        const void *data         = nullptr;
        esp_partition_mmap_handle_t handle;
        const auto err = esp_partition_mmap(g_part, offset, length, ESP_PARTITION_MMAP_DATA, &data, &handle);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "Cannot verify assets at %lu: %s", (unsigned long)offset, esp_err_to_name(err));
            return false;
        }
        crc = esp_rom_crc32_le(crc, static_cast<const uint8_t *>(data), length);
        esp_partition_munmap(handle);
    }
    if (crc != kBlobCrc32) {
        ESP_LOGE(kTag, "CRC32 %08lx, expected %08lx. Run idf.py flash", (unsigned long)crc, (unsigned long)kBlobCrc32);
        return false;
    }
    ESP_LOGI(kTag, "Verified assets CRC32 %08lx", (unsigned long)crc);
    return true;
}

bool map_group(Group g, const uint8_t *&base, esp_partition_mmap_handle_t &handle)
{
    const GroupInfo &gi = kGroups[g];
    if (gi.size == 0) {
        base   = nullptr;
        handle = 0;
        return true;
    }
    if (!g_part) return false;
    if (gi.offset + gi.size > g_part->size) {
        ESP_LOGE(kTag, "group %u outside assets partition", unsigned(g));
        return false;
    }
    const void *ptr     = nullptr;
    const esp_err_t err = esp_partition_mmap(g_part, gi.offset, gi.size, ESP_PARTITION_MMAP_DATA, &ptr, &handle);
    if (err != ESP_OK || !ptr) {
        ESP_LOGE(kTag, "map group %u (off 0x%lx, %lu KB) failed: %s", unsigned(g), (unsigned long)gi.offset,
                 (unsigned long)(gi.size / 1024), esp_err_to_name(err));
        base   = nullptr;
        handle = 0;
        return false;
    }
    base = static_cast<const uint8_t *>(ptr);
    return true;
}

}  // namespace

bool mount(bool profile_resume)
{
    if (g_common) return true;
    // Only local::boot_page() accepts an intentional software profile switch.
    const bool reuse = profile_resume && verified_crc == kBlobCrc32;
    verified_crc     = 0;
    g_part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x40), "assets");
    if (!g_part) {
        ESP_LOGE(kTag, "assets partition not found (flash partition table + assets.bin)");
        return false;
    }
    if (g_part->size < kBlobSize) {
        ESP_LOGE(kTag, "assets partition too small: %lu < %lu", (unsigned long)g_part->size, (unsigned long)kBlobSize);
        return false;
    }
    if (!reuse && !verify_blob()) return false;
    if (!map_group(G_COMMON, g_common, g_common_handle)) return false;
    verified_crc = kBlobCrc32;
    if (reuse) ESP_LOGI(kTag, "Reusing verified assets on profile switch");
    ESP_LOGI(kTag, "mounted blob %lu KB, common %lu KB at %p (%u assets)", (unsigned long)(kBlobSize / 1024),
             (unsigned long)(kGroups[G_COMMON].size / 1024), g_common, unsigned(A_COUNT));
    return true;
}

bool ok()
{
    return g_common != nullptr;
}
const uint8_t *data()
{
    return g_common;
}

const uint16_t *song_font()
{
    if (!ok()) return nullptr;
    static esp_partition_mmap_handle_t handle;
    static const void *base;
    if (!base && esp_partition_mmap(g_part, kSongFontOffset, 4 + 2 * kSongGlyphs, ESP_PARTITION_MMAP_DATA, &base,
                                    &handle) != ESP_OK)
        return nullptr;
    if (memcmp(base, "M5T2", 4)) return nullptr;
    return static_cast<const uint16_t *>(base) + 2;
}

bool read_glyph(uint32_t index, unsigned size, uint8_t *dst)
{
    if (!g_part || index >= kSongGlyphs) return false;
    constexpr uint32_t start = kSongFontOffset + 4 + 2 * kSongGlyphs;
    static_assert(start + (144 + 64 + 49) * kSongGlyphs == kBlobSize);
    const unsigned bytes  = size * size / 4;
    const unsigned offset = size == 24 ? 0 : size == 16 ? 144 : 144 + 64;
    return esp_partition_read(g_part, start + offset * kSongGlyphs + bytes * index, dst, bytes) == ESP_OK;
}

}  // namespace assets
