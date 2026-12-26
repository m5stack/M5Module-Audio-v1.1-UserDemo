#pragma once
#include "assets.h"

namespace assets {
// Map the read-only artwork and glyph index for the lifetime of the firmware.
// A deliberate profile restart may reuse the current boot's CRC verification.
bool mount(bool profile_resume);
bool ok();
const uint8_t *data();
const uint16_t *song_font();
// Copy a packed 2-bit glyph from flash into the caller's RTC cache slot.
bool read_glyph(uint32_t index, unsigned size, uint8_t *dst);
}  // namespace assets
