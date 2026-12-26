#include "storage/paths.h"
#include "media/pipeline.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>

namespace media {
namespace {
using local::Browser;
using local::Kind;
// Only the audio worker accesses these paths. Keep display labels separate
// from the full UTF-8 filenames used for file I/O.
char directory[512] = DECK_TF_ROOT;
char selected[256];

Kind kind_of(const dirent &entry)
{
    if (entry.d_type == DT_DIR) return Kind::Folder;
    auto ext = strrchr(entry.d_name, '.');
    if (ext && !strcasecmp(ext, ".wav")) return Kind::Wav;
    if (ext && !strcasecmp(ext, ".mp3")) return Kind::Mp3;
    if (ext && (!strcasecmp(ext, ".aac") || !strcasecmp(ext, ".adts") || !strcasecmp(ext, ".acc"))) return Kind::Aac;
    if (ext && !strcasecmp(ext, ".m4a")) return Kind::M4a;
    return Kind::File;
}

bool playable(Kind kind)
{
    return audio_label(kind) != nullptr;
}

// Avoid truncating a UTF-8 codepoint. Keep the extension visible on long names.
void label(char *dest, size_t size, const char *name)
{
    size_t len      = strlen(name);
    const char *ext = strrchr(name, '.');
    if (!ext || strlen(ext) > 5) ext = name + len;
    size_t i = 0;
    int px   = 0;
    while (i < len) {
        unsigned char c = name[i];
        int bytes       = c < 128 ? 1 : c < 224 ? 2 : c < 240 ? 3 : 4;
        px += bytes == 1 ? 8 : 14;
        if (px > 180 || i + bytes + 9 >= size) break;
        i += bytes;
    }
    if (i >= len)
        strlcpy(dest, name, size);
    else {
        if (name + i > ext) i = ext - name;
        snprintf(dest, size, "%.*s...%s", int(i), name, ext);
    }
}

bool visible(const dirent *entry)
{
    return strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..");
}

bool path_for(char *path, size_t capacity)
{
    int len = snprintf(path, capacity, "%s/%s", directory, selected);
    return len > 0 && size_t(len) < capacity;
}

// Scan with bounded RAM. Keep only four display names in the sliding window. Recount
// on directory entry, and remember the child when navigating to its parent.
void list(local::Status &s, int cursor, const char *child = nullptr, bool recount = true)
{
    Browser &b = s.browser;
    b.preview  = false;
    b.nested   = strcmp(directory, DECK_TF_ROOT) != 0;
    label(b.folder, sizeof(b.folder), b.nested ? strrchr(directory, '/') + 1 : "TF");
    s.active  = false;
    s.elapsed = s.duration = 0;
    s.name[0] = selected[0] = 0;
    for (auto &item : b.items) item = {};
    DIR *dir = mount() ? opendir(directory) : nullptr;
    if (!dir) {
        b.cursor = b.count = 0;
        strlcpy(s.message, "TF unavailable", sizeof(s.message));
        return;
    }
    const auto opened = esp_timer_get_time();
    if (recount) {
        b.count = 0;
        while (auto *entry = readdir(dir)) {
            if (!visible(entry)) continue;
            if (child && !strcmp(entry->d_name, child)) cursor = b.count;
            ++b.count;
        }
        rewinddir(dir);
    }
    b.cursor        = b.count ? (cursor + b.count) % b.count : 0;
    const int first = b.first();
    int index       = 0;
    while (index < first + Browser::rows) {
        auto *entry = readdir(dir);
        if (!entry) break;
        if (!visible(entry)) continue;
        if (index >= first) {
            auto &item = b.items[index - first];
            item.kind  = kind_of(*entry);
            label(item.label, sizeof(item.label), entry->d_name);
            if (index == b.cursor) strlcpy(selected, entry->d_name, sizeof(selected));
        }
        ++index;
    }
    closedir(dir);
    if (recount)
        ESP_LOGI("media", "TF list %d entries in %u ms", b.count, unsigned((esp_timer_get_time() - opened) / 1000));
    if (!selected[0]) {
        b.count = b.cursor = 0;
        strlcpy(s.message, "Empty folder", sizeof(s.message));
        return;
    }
    if (b.current().kind == Kind::Folder) {
        strlcpy(s.message, "Folder", sizeof(s.message));
        return;
    }
    char path[sizeof(directory) + sizeof(selected) + 1];
    struct stat info {};
    if (!path_for(path, sizeof(path)) || stat(path, &info)) {
        strlcpy(s.message, "Read error", sizeof(s.message));
        return;
    }
    const char *type = audio_label(b.current().kind);
    if (!type) type = "File";
    snprintf(s.message, sizeof(s.message), "%s   /   %lu KB", type,
             (unsigned long)((uint64_t(info.st_size) + 1023) / 1024));
}

// Pick an audio sibling in directory order, skipping folders and other files.
int adjacent(const Browser &b, int direction)
{
    DIR *dir = opendir(directory);
    if (!dir) return -1;
    int first = -1, last = -1, prev = -1, next = -1, index = 0;
    while (auto *entry = readdir(dir)) {
        if (!visible(entry)) continue;
        if (playable(kind_of(*entry))) {
            if (first < 0) first = index;
            if (index < b.cursor) prev = index;
            if (index > b.cursor && next < 0) next = index;
            last = index;
        }
        ++index;
    }
    closedir(dir);
    return direction < 0 ? (prev >= 0 ? prev : last) : (next >= 0 ? next : first);
}
}  // namespace

void reset_browser()
{
    selected[0] = 0;
    strlcpy(directory, DECK_TF_ROOT, sizeof(directory));
}

void browse(local::Status &s)
{
    close();
    strlcpy(directory, DECK_TF_ROOT, sizeof(directory));
    list(s, 0);
}

void end_preview(local::Status &s, const char *reason)
{
    close();
    list(s, s.browser.cursor);
    if (reason) strlcpy(s.message, reason, sizeof(s.message));
}

static TrackOpen preview_selected(local::Status &s)
{
    char path[sizeof(directory) + sizeof(selected) + 1];
    if (!path_for(path, sizeof(path))) {
        fail(s, "Path too long");
        return TrackOpen::Failed;
    }
    const auto result = open_track(s, path);
    s.active = s.browser.preview = result == TrackOpen::Ready;
    return result;
}

void player_key(local::Status &s, int key, bool held)
{
    auto &b = s.browser;
    int dir = key - 1;
    if (b.preview) {
        if (!dir) {
            if (held)
                end_preview(s, nullptr);
            else
                s.active = !s.active;
            return;
        }
        close();
        // Bound retries even on large directories or a card changed mid-scan.
        const int origin = b.cursor;
        const int limit  = std::min(b.count, 8);
        for (int attempt = 0; attempt < limit; ++attempt) {
            const int target = adjacent(b, dir);
            list(s, target < 0 ? 0 : target, nullptr, false);
            if (target < 0 || !b.count || !playable(b.current().kind)) return;
            if (preview_selected(s) != TrackOpen::Invalid || target == origin) return;
        }
        return;
    } else if (held && !dir && b.nested) {
        char *slash = strrchr(directory, '/');
        *slash      = 0;
        list(s, 0, slash + 1);
        return;
    } else if (!b.count) {
        list(s, 0);
        return;
    } else if (dir) {
        const int step = held && b.count > Browser::rows ? Browser::rows : 1;
        list(s, b.cursor + dir * step, nullptr, false);
        return;
    } else if (b.current().kind == Kind::Folder) {
        char path[sizeof(directory)];
        if (!path_for(path, sizeof(path))) {
            strlcpy(s.message, "Path too long", sizeof(s.message));
            return;
        }
        strlcpy(directory, path, sizeof(directory));
        list(s, 0);
        return;
    }
    if (!b.count || !playable(b.current().kind)) {
        strlcpy(s.message, "Preview: WAV / MP3 / AAC / M4A", sizeof(s.message));
        return;
    }
    preview_selected(s);
}
}  // namespace media
