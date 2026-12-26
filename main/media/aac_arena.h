#pragma once

namespace aac_arena {
// Acquire before opening the codec. Close all decoder handles before release()
// so the allocator wrappers never free a pointer after LVGL reclaims the buffer.
bool acquire();
void release();
}  // namespace aac_arena
