#include "storage/paths.h"
#include "media/pipeline.h"
#include "media/wav.h"
#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <memory>
#include <new>

namespace media {
namespace {
char recording[32];
uint32_t bytes;
// Batch consecutive PCM writes into whole sectors. Only the audio worker owns the file.
std::unique_ptr<char[]> record_buffer;
}  // namespace

void release_record_buffer()
{
    record_buffer.reset();
}

bool begin_record(local::Status &s)
{
    if (!mount()) return fail(s, "Insert FAT32 TF card");
    for (int i = 1; i <= 9999; ++i) {
        snprintf(recording, sizeof(recording), storage::recording_pattern, i);
        int fd = open(recording, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0) {
            if (errno == EEXIST) continue;
            break;
        }
        file = fdopen(fd, "wb");
        if (!file) {
            ::close(fd);
            unlink(recording);
            break;
        }
        record_buffer.reset(new (std::nothrow) char[8192]);
        if (!record_buffer || setvbuf(file, record_buffer.get(), _IOFBF, 8192)) {
            finish(false);
            return fail(s, "Record buffer failed");
        }
        WavHeader h;
        bytes = 0;
        if (fwrite(&h, sizeof(h), 1, file) != 1) {
            finish(false);
            break;
        }
        strlcpy(s.name, recording + sizeof(DECK_TF_ROOT), sizeof(s.name));
        return true;
    }
    return fail(s, "Cannot create WAV");
}

bool record(const int16_t *samples, size_t frames)
{
    if (!file || bytes > 0x7fff0000) return false;
    size_t written = fwrite(samples, 4, frames, file);
    bytes += written * 4;
    return written == frames;
}

bool finish(bool save)
{
    if (!file) return false;
    WavHeader h;
    h.size += bytes;
    h.length = bytes;
    bool ok  = !save || (!fseek(file, 0, SEEK_SET) && fwrite(&h, sizeof(h), 1, file) == 1);
    if (fclose(file)) ok = false;
    record_buffer.reset();
    file = nullptr;
    if (!save && unlink(recording)) ok = false;
    return ok;
}
}  // namespace media
