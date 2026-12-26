#include "board/display_config.h"
#include "aac_arena.h"
#include "board/board.h"
#include <cstring>
#include <cstdint>

// esp_audio_codec 2.5.0 needs one 35460-byte contiguous AAC-LC allocation.
// The 56-row display buffer is loaned during AAC and network playback.
namespace aac_arena {
static void *area;
static size_t used;
static constexpr size_t capacity = board::panel::dma_bytes;
static_assert(capacity >= 35460 && capacity % 16 == 0, "AAC workspace requires a 16-byte aligned capacity");
bool acquire()
{
    area = board::loan_display(true);
    return area != nullptr;
}

void release()
{
    if (!area) return;
    used = 0;
    area = nullptr;
    board::loan_display(false);
}

static void *take(size_t bytes)
{
    // Large decoder workspaces live until close. Small allocations and
    // temporary objects stay on the ordinary heap.
    if (!area || bytes < 1024 || bytes > capacity - used) return nullptr;
    auto *p = static_cast<uint8_t *>(area) + used;
    used += (bytes + 15) & ~size_t(15);
    return p;
}
}  // namespace aac_arena
extern "C" {
void *__real_media_lib_module_malloc(const char *, size_t);
void *__real_media_lib_module_calloc(const char *, size_t, size_t);
void __real_media_lib_free(void *);
void *__wrap_media_lib_module_malloc(const char *module, size_t bytes)
{
    if (void *p = aac_arena::take(bytes)) return p;
    return __real_media_lib_module_malloc(module, bytes);
}

void *__wrap_media_lib_module_calloc(const char *module, size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size) return nullptr;
    if (void *p = aac_arena::take(count * size)) return memset(p, 0, count * size);
    return __real_media_lib_module_calloc(module, count, size);
}

void __wrap_media_lib_free(void *p)
{
    auto offset = reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(aac_arena::area);
    if (!aac_arena::area || offset >= aac_arena::capacity) __real_media_lib_free(p);
}
}
