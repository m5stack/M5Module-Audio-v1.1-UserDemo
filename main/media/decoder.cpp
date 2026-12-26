#include "media/pipeline.h"
#include "apps/bluetooth/now_playing.h"
#include "esp_http_client.h"
#include "esp_mp3_dec.h"
#include "esp_aac_dec.h"
#include "aac_arena.h"
#include "m4a.h"
#include "esp_log.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include "media/wav.h"

namespace media {
FILE *file;
namespace {
uint32_t remaining;
uint64_t position;
int channels;
void *decoder;
bool aac;
std::unique_ptr<M4a> m4a;
struct Buffer {
    uint8_t encoded[8128];
    int16_t pcm[2304];
    size_t used = 0;
    int begin = 0, end = 0;
    bool eof = false;
};
static_assert(sizeof(Buffer) <= now_playing::side * now_playing::side * sizeof(uint16_t));
std::unique_ptr<Buffer> owned_buffer;
Buffer *buffer;

bool wav(local::Status &s)
{
    WavHeader h;
    if (fread(&h, 1, 12, file) != 12 || memcmp(h.riff, "RIFF", 4) || memcmp(h.wave, "WAVE", 4)) return false;
    bool format = false;
    for (int i = 0; i < 64; ++i) {
        struct {
            char id[4];
            uint32_t size;
        } chunk;
        if (fread(&chunk, sizeof(chunk), 1, file) != 1 || chunk.size > 0x7ffffff0) return false;
        if (!memcmp(chunk.id, "fmt ", 4)) {
            if (chunk.size < 16 || fread(&h.format, 1, 16, file) != 16) return false;
            if (h.format != 1 || h.bits != 16 || (h.channels != 1 && h.channels != 2) || h.rate < 16000 ||
                h.rate > 48000 || h.align != h.channels * 2)
                return false;
            chunk.size -= 16;
            format = true;
        } else if (!memcmp(chunk.id, "data", 4) && format) {
            channels   = h.channels;
            remaining  = chunk.size;
            s.rate     = h.rate;
            s.duration = uint64_t(remaining) * 1000 / h.align / h.rate;
            return remaining >= h.align;
        }
        if (fseek(file, chunk.size + (chunk.size & 1), SEEK_CUR)) return false;
    }
    return false;
}

}  // namespace

bool fail(local::Status &s, const char *reason)
{
    close();
    s.name[0] = 0;
    snprintf(s.message, sizeof(s.message), "%s", reason);
    ESP_LOGW("media", "%s", reason);
    return false;
}

bool prepare_buffer()
{
    // The audio worker closes the stream before returning the thumbnail to BT.
    if (void *scratch = now_playing::local_scratch()) {
        buffer = new (scratch) Buffer;
    } else {
        owned_buffer.reset(new (std::nothrow) Buffer);
        buffer = owned_buffer.get();
    }
    return buffer != nullptr;
}

namespace {
bool open_codec(bool use_aac)
{
    aac = use_aac;
    if ((aac || streaming()) && !aac_arena::acquire()) return false;
    if (!aac) return esp_mp3_dec_open(nullptr, 0, &decoder) == ESP_AUDIO_ERR_OK;
    esp_aac_dec_cfg_t cfg = ESP_AAC_DEC_CONFIG_DEFAULT();
    return esp_aac_dec_open(&cfg, sizeof(cfg), &decoder) == ESP_AUDIO_ERR_OK;
}

// Confirm the following header at the calculated frame boundary. An arbitrary
// connection offset can otherwise produce a false sync inside compressed data.
size_t frame_bytes(const uint8_t *p)
{
    static constexpr int rates[] = {44100, 48000, 32000};
    static constexpr int mpeg1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    static constexpr int mpeg2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    const unsigned version       = (p[1] >> 3) & 3;
    const unsigned rate          = (p[2] >> 2) & 3;
    const unsigned bitrate       = p[2] >> 4;
    if (p[0] != 0xff || (p[1] & 0xe6) != 0xe2 || version < 2 || rate == 3 || !bitrate || bitrate == 15) return 0;
    const int kbps = version == 3 ? mpeg1[bitrate] : mpeg2[bitrate];
    return 144000 * kbps / rates[rate] + ((p[2] >> 1) & 1);
}

size_t adts_bytes(const uint8_t *p)
{
    if (p[0] != 0xff || (p[1] & 0xf6) != 0xf0 || (p[2] >> 6) != 1 || (p[2] & 60) > 48) return 0;
    unsigned n = ((p[3] & 3) << 11) | (p[4] << 3) | (p[5] >> 5);
    return n > 7 && n <= 4096 ? n : 0;
}

void consume(Buffer &b, size_t count)
{
    b.used -= count;
    memmove(b.encoded, b.encoded + count, b.used);
}

}  // namespace

int decode(local::Status &s)
{
    auto &b           = *buffer;
    const bool stream = streaming();
    int timeouts      = 0;
    for (int tries = 0; tries < 24; ++tries) {
        if (m4a) {
            int len = m4a->frame(file, b.encoded, sizeof(b.encoded));
            if (len <= 0) return len;
            b.used = len;
        }
        const size_t target = stream ? (position ? 7104 : 6144) : 4104;
        while (!m4a && b.used < target && !b.eof) {
            size_t room      = sizeof(b.encoded) - b.used;
            const bool spare = stream && position && b.used >= 1800 && tries == 0;
            if (stream) room = std::min<size_t>(room, 1024);
            auto *dest = b.encoded + b.used;
            int n;
            if (stream)
                n = receive_stream(dest, room, spare);
            else
                n = fread(dest, 1, room, file);
            if (n == -ESP_ERR_HTTP_EAGAIN) {
                if (spare || (b.used >= 1800 && !tries)) break;
                if (++timeouts <= 1200) continue;
            }
            if (n < 0) return network_error;
            if (!n) b.eof = true;
            b.used += n;
            if (spare) break;
        }
        if (!b.used) return position ? 0 : -1;
        size_t skip = 0, length = 0;
        bool is_aac = false;
        while (skip + 7 <= b.used) {
            const auto *p = b.encoded + skip;
            length        = adts_bytes(p);
            is_aac        = length != 0;
            if (!length) length = frame_bytes(p);
            if (length && (!decoder || aac == is_aac)) {
                if (decoder || b.eof) break;
                if (skip + length + 7 > b.used) {
                    length = 0;
                    break;
                }
                const auto *next = p + length;
                if (is_aac ? adts_bytes(next) != 0 : frame_bytes(next) != 0) break;
            }
            ++skip;
            length = 0;
        }
        if (skip) consume(b, skip);
        if (!length || b.used < length) {
            if (b.eof) return position ? 0 : -1;
            continue;
        }
        if (!decoder && !open_codec(is_aac)) return no_memory;
        esp_audio_dec_in_raw_t in{};
        in.buffer = b.encoded;
        in.len    = length;
        esp_audio_dec_out_frame_t out{};
        out.buffer = reinterpret_cast<uint8_t *>(b.pcm);
        out.len    = sizeof(b.pcm);
        esp_audio_dec_info_t info{};
        auto result =
            aac ? esp_aac_dec_decode(decoder, &in, &out, &info) : esp_mp3_dec_decode(decoder, &in, &out, &info);
        if (result == ESP_AUDIO_ERR_MEM_LACK) return no_memory;
        if (in.consumed > length) return -1;
        consume(b, length);
        if (result == ESP_AUDIO_ERR_OK && out.decoded_size) {
            if (info.bits_per_sample != 16 || !info.channel || info.channel > 2 || info.sample_rate < 16000 ||
                info.sample_rate > 48000)
                return -1;
            channels = info.channel;
            s.rate   = info.sample_rate;
            b.begin  = 0;
            b.end    = out.decoded_size / (2 * channels);
            return b.end;
        }
    }
    return -1;
}

void describe_stream(local::Status &s, bool hls)
{
    const char *live =
        hls ? (aac ? "LIVE  /  HLS · AAC" : "LIVE  /  HLS · MP3") : (aac ? "LIVE  /  AAC" : "LIVE  /  MP3");
    strlcpy(s.message, live, sizeof(s.message));
    ESP_LOGI("radio", "%s %u Hz channels=%d heap=%u", live, unsigned(s.rate), channels,
             unsigned(esp_get_free_heap_size()));
}

TrackOpen open_track(local::Status &s, const char *path)
{
    using local::Kind;
    auto reject = [&](const char *why, TrackOpen result = TrackOpen::Failed) {
        fail(s, why);
        return result;
    };
    file = fopen(path, "rb");
    if (!file) return reject("Cannot open file");
    s.duration = s.elapsed = 0;
    if (s.browser.current().kind == Kind::Wav) {
        if (!wav(s)) {
            if (ferror(file)) return reject("Read error");
            return reject("Need PCM16 WAV 16-48k", TrackOpen::Invalid);
        }
    } else {
        uint8_t id[10];
        const auto kind          = s.browser.current().kind;
        const size_t header_size = fread(id, 1, sizeof(id), file);
        // Some .aac downloads contain an MP4 audio track instead of ADTS frames.
        const bool mp4 = kind == Kind::M4a || (kind == Kind::Aac && header_size >= 8 && !memcmp(id + 4, "ftyp", 4));
        if (header_size == sizeof(id) && !memcmp(id, "ID3", 3)) {
            uint32_t size = 0;
            for (int i = 6; i <= 9; ++i) size = (size << 7) | (id[i] & 127);
            if (fseek(file, size, SEEK_CUR)) return reject("ID3 read failed");
        } else
            rewind(file);
        if (mp4) {
            m4a.reset(new (std::nothrow) M4a{});
            if (!m4a) return reject("Audio buffer failed");
            if (!m4a->parse(file, s.duration)) {
                if (ferror(file)) return reject("Read error");
                return reject("Need AAC-LC audio", TrackOpen::Invalid);
            }
        }
        if (!prepare_buffer() || !open_codec(kind != Kind::Mp3)) return reject("Audio buffer failed");
        int first = decode(s);
        if (first == no_memory) return reject("Audio buffer failed");
        if (first <= 0) {
            if (ferror(file)) return reject("Read error");
            return reject("Read / format error", TrackOpen::Invalid);
        }
    }
    strlcpy(s.message, audio_label(s.browser.current().kind), sizeof(s.message));
    return TrackOpen::Ready;
}

void close()
{
    if (file) fclose(file);
    if (decoder) {
        if (aac)
            esp_aac_dec_close(decoder);
        else
            esp_mp3_dec_close(decoder);
    }
    aac_arena::release();
    aac = false;
    m4a.reset();
    close_stream();
    file    = nullptr;
    decoder = nullptr;
    if (buffer && !owned_buffer) buffer->~Buffer();
    buffer = nullptr;
    owned_buffer.reset();
    position = 0;
}

int read(local::Status &s, int16_t *samples, int capacity)
{
    int n;
    if (decoder) {
        auto &b = *buffer;
        if (b.begin == b.end) {
            int decoded = decode(s);
            if (decoded <= 0) return decoded;
        }
        n = std::min(capacity, b.end - b.begin);
        memcpy(samples, &b.pcm[b.begin * channels], n * channels * 2);
        b.begin += n;
    } else {
        if (!file) return -1;
        int width = 2 * channels;
        int count = std::min(capacity, int(remaining / width));
        if (!count) return 0;
        n = fread(samples, width, count, file);
        if (!n) return -1;
        remaining -= n * width;
    }
    if (channels == 1) {
        for (int i = n - 1; i >= 0; --i) samples[2 * i + 1] = samples[2 * i] = samples[i];
    }
    position += n;
    s.elapsed = position * 1000 / s.rate;
    return n;
}
}  // namespace media
