#include "storage/paths.h"
#include "lyrics.h"
#include "now_playing.h"
#include "media/media.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgfx/utility/lgfx_tjpgd.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

namespace now_playing {
namespace {
constexpr char tag[]       = "track";
constexpr uint32_t unknown = UINT32_MAX;
constexpr int handle_size  = ESP_AVRC_CA_IMAGE_HANDLE_LEN;
constexpr size_t capacity  = 12 * 1024;  // unread bytes, independent of JPEG length
std::atomic<bool> stopping{false}, running{false};
constexpr uint8_t fields =
    ESP_AVRC_MD_ATTR_TITLE | ESP_AVRC_MD_ATTR_ARTIST | ESP_AVRC_MD_ATTR_ALBUM | ESP_AVRC_MD_ATTR_PLAYING_TIME;
// The BTC callback, worker and UI only lock for short state copies. The worker
// alone touches FATFS and the JPEG decoder. No Bluetooth calls under the lock.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
struct Guard {
    Guard()
    {
        portENTER_CRITICAL(&lock);
    }
    ~Guard()
    {
        portEXIT_CRITICAL(&lock);
    }
};
uint32_t clock_ms()
{
    return esp_timer_get_time() / 1000;
}
struct Track {
    Song song;
    uint32_t position = unknown, stamp = 0, duration = 0;
    bool playing                = false;
    uint8_t handle[handle_size] = {};
};
Track track;
// AVRCP reports the player's state. A2DP may keep sending silence for seconds
// after pause, so only use its transport state until the first player report.
bool playback_known;
struct PlaybackRequest {
    bool active, play;
    uint8_t label;
    uint32_t sent;
};
PlaybackRequest request;
bool query_status;
char lyric_lines[3][192];
bool has_lyrics;
uint32_t generation = 1, changed_at, published;
bool connected, refresh, art_connected;
bool art_supported;
uint32_t retry_at;
unsigned retries;
constexpr uint16_t art_mtu = 672;
uint16_t *pixels;
bool visible, borrowed;

// Only word accesses are legal in ESP32's spare instruction RAM. Keeping the
// unread OBEX bytes in a ring leaves byte-addressable RAM for SBC and FATFS.
volatile uint32_t *jpeg;
enum class Transfer { Idle, Receiving, Ready };
Transfer transfer;
uint32_t request_id, requested_at;
size_t received, consumed;
bool overflow;

uint32_t position_at(uint32_t now)
{
    if (track.position == unknown) return unknown;
    uint32_t pos = track.position;
    if (request.active ? request.play : track.playing) pos += now - track.stamp;
    return track.duration ? std::min(pos, track.duration) : pos;
}

void finish_request(uint32_t now)
{
    track.position = position_at(now);
    track.stamp    = now;
    request.active = false;
    query_status   = true;
}

void playback_report(esp_avrc_playback_stat_t status, uint32_t now, uint32_t position)
{
    if (!connected || status == ESP_AVRC_PLAYBACK_ERROR) return;
    const bool play              = status == ESP_AVRC_PLAYBACK_PLAYING;
    const auto previous_position = position_at(now);
    playback_known               = true;
    track.playing                = play;
    // A response already in flight may even match the second of two taps.
    // Wait for a fresh status poll before releasing the local toggle.
    if (request.active && (request.play != play || now - request.sent < 250 || position == unknown)) return;
    track.position = position == unknown ? previous_position : position;
    track.stamp    = now;
    request.active = false;
}

void changed(uint32_t now)
{
    ++generation;
    changed_at = now;
    visible    = false;
    if (transfer == Transfer::Ready) transfer = Transfer::Idle;
}

void reset(uint32_t now)
{
    track          = {};
    request        = {};
    playback_known = query_status = false;
    changed(now);
    refresh = true;
}

void copy_text(char *dst, size_t size, const uint8_t *src, size_t length)
{
    size_t n = std::min(length, size - 1);
    while (n && n < length && (src[n] & 0xc0) == 0x80) --n;
    for (size_t i = 0; i < n; i++) dst[i] = src[i] < 32 ? ' ' : char(src[i]);
    while (n && dst[n - 1] == ' ') --n;
    dst[n] = 0;
}

// Android players with Bluetooth lyrics enabled report a new title for each
// line and encode the stable identity as "artist/song". Wait for the complete
// response before publishing anything, including the independently sent handle.
struct Pending {
    Song fields;
    uint8_t handle[handle_size] = {};
    uint32_t stamp              = 0;
    bool dirty                  = false;
};
Pending pending;
char live_lines[2][192];
bool live;
uint32_t tint = 0x763947;

void attribute(uint8_t id, const uint8_t *src, int length, uint32_t now)
{
    if (length < 0 || (!src && length)) return;
    if (id == ESP_AVRC_MD_ATTR_PLAYING_TIME) {
        char time[16];
        copy_text(time, sizeof(time), src, length);
        const auto duration = strtoul(time, nullptr, 10);
        Guard guard;
        if (duration && duration != unknown) track.duration = duration;
        return;
    }
    Guard guard;
    if (!connected) return;
    auto &song = pending.fields;
    switch (id) {
        case ESP_AVRC_MD_ATTR_TITLE:
            copy_text(song.title, sizeof(song.title), src, length);
            break;
        case ESP_AVRC_MD_ATTR_ARTIST:
            copy_text(song.artist, sizeof(song.artist), src, length);
            break;
        case ESP_AVRC_MD_ATTR_ALBUM:
            copy_text(song.album, sizeof(song.album), src, length);
            break;
        case ESP_AVRC_MD_ATTR_COVER_ART:
            if (!art_connected || length != handle_size) return;
            memcpy(pending.handle, src, handle_size);
            break;
        default:
            return;
    }
    pending.dirty = true;
    pending.stamp = now;
}

// Called with the state lock held. Ignore empty transitional responses. A slash
// alone is ambiguous (collaborations, AC/DC), so require corroborating fields.
void publish(uint32_t now)
{
    if (!pending.dirty || now - pending.stamp < 90) return;
    pending.dirty   = false;
    const auto &raw = pending.fields;
    if (!raw.title[0] && !raw.artist[0]) return;
    const auto &old        = track.song;
    const char *slash      = strrchr(raw.artist, '/');
    const bool new_art     = pending.handle[0] && memcmp(pending.handle, track.handle, handle_size);
    const bool same_art    = !new_art && track.handle[0];
    const bool same_artist = !strcmp(raw.artist, old.artist);
    const bool changing_line =
        same_artist && same_art && strcmp(raw.title, old.title) && track.position != unknown && track.position > 3000;
    const bool packed = slash && slash != raw.artist && slash[1] &&
                        (!strcmp(slash + 1, raw.album) || !strcmp(slash + 1, old.title) || changing_line);
    Song song = raw;
    if (packed) {
        song.artist[slash - raw.artist] = 0;
        strlcpy(song.title, slash + 1, sizeof(song.title));
    }
    const bool different = strcmp(song.title, old.title) || strcmp(song.artist, old.artist);
    // The phone may first announce the old title with a reset position, then
    // publish the new artwork and artist a few hundred milliseconds later.
    if (different && !new_art && same_art && !packed && now - pending.stamp < 750) {
        pending.dirty = true;
        return;
    }
    if (different || new_art) {
        changed(now);
        if (new_art) memcpy(track.handle, pending.handle, handle_size);
        if (different) memset(live_lines, 0, sizeof(live_lines));
    }
    track.song = song;
    live       = packed;
    if (live && strcmp(raw.title, live_lines[1])) {
        strcpy(live_lines[0], live_lines[1]);
        strcpy(live_lines[1], raw.title);
    }
}

void receive(const esp_avrc_ct_cb_param_t &p)
{
    const auto &data = p.cover_art_data;
    Guard guard;
    if (transfer != Transfer::Receiving) return;
    if (data.status != ESP_BT_STATUS_SUCCESS) {
        transfer = Transfer::Idle;
        return;
    }
    if (data.data_len > capacity - (received - consumed) || request_id != generation || (data.data_len && !data.p_data))
        overflow = true;
    if (!overflow) {
        for (unsigned i = 0; i < data.data_len; ++i, ++received) {
            const unsigned shift = (received % 4) * 8;
            const auto index     = (received % capacity) / 4;
            const uint32_t word  = shift ? jpeg[index] : 0;
            jpeg[index]          = word | (uint32_t(data.p_data[i]) << shift);
        }
    }
    if (data.final) transfer = !overflow && received ? Transfer::Ready : Transfer::Idle;
}

void subscribe(esp_avrc_rn_event_ids_t id)
{
    // Use a separate transaction label for each long-lived registration.
    esp_avrc_ct_send_register_notification_cmd(id, id, id == ESP_AVRC_RN_PLAY_POS_CHANGED ? 1 : 0);
}

struct Image {
    FILE *file;
    unsigned width = 0, height = 0;
};
uint32_t read_image(void *ctx, uint8_t *out, uint32_t n)
{
    auto &image = *static_cast<Image *>(ctx);
    if (image.file) {
        if (out) return fread(out, 1, n, image.file);
        return fseek(image.file, n, SEEK_CUR) ? 0 : n;
    }
    // TJpgDec may request a full block before the next OBEX packet arrives.
    // Only the worker waits. Never hold the callback lock while sleeping.
    uint32_t done = 0;
    while (done < n && !stopping) {
        size_t take;
        {
            Guard guard;
            if (transfer == Transfer::Idle || overflow || request_id != generation || clock_ms() - requested_at >= 8000)
                return 0;
            take = std::min<size_t>({received - consumed, n - done, 256});
            if (!take && transfer == Transfer::Ready) break;
            if (out) {
                for (size_t i = 0; i < take; ++i) {
                    const size_t pos = (consumed + i) % capacity;
                    out[done + i]    = jpeg[pos / 4] >> ((pos % 4) * 8);
                }
            }
            consumed += take;
            done += take;
        }
        if (!take) vTaskDelay(pdMS_TO_TICKS(3));
    }
    return done;
}

uint32_t tile(void *ctx, void *rgb, JRECT *rect)
{
    const auto &image  = *static_cast<Image *>(ctx);
    const auto *src    = static_cast<uint8_t *>(rgb);
    const unsigned w   = rect->right - rect->left + 1;
    const unsigned dim = std::min(image.width, image.height);
    const unsigned dx = (image.width - dim) / 2, dy = (image.height - dim) / 2;
    for (unsigned y = 0; y < side; ++y) {
        const unsigned sy = dy + y * dim / side;
        if (sy < rect->top || sy > rect->bottom) continue;
        for (unsigned x = 0; x < side; ++x) {
            const unsigned sx = dx + x * dim / side;
            if (sx < rect->left || sx > rect->right) continue;
            const auto *p        = src + 3 * ((sy - rect->top) * w + sx - rect->left);
            pixels[y * side + x] = ((p[0] & 248) << 8) | ((p[1] & 252) << 3) | (p[2] >> 3);
        }
    }
    return 1;
}

uint32_t cover_tint()
{
    // Weight saturated midtones more heavily than white borders or shadows.
    unsigned red = 0, green = 0, blue = 0, total = 0;
    for (int i = 0; i < side * side; i += 3) {
        const unsigned p = pixels[i];
        const unsigned r = (p >> 11) * 8, g = ((p >> 5) & 63) * 4, b = (p & 31) * 8;
        const unsigned weight = 8 + std::max({r, g, b}) - std::min({r, g, b});
        red += r * weight;
        green += g * weight;
        blue += b * weight;
        total += weight;
    }
    red /= total;
    green /= total;
    blue /= total;
    const unsigned peak = std::max({red, green, blue, 50u});
    return ((24 + 104 * red / peak) << 16) | ((22 + 88 * green / peak) << 8) | (30 + 98 * blue / peak);
}

bool decode(FILE *file)
{
    std::unique_ptr<uint8_t[]> pool(new (std::nothrow) uint8_t[4096]);
    if (!pool) return false;
    lgfxJdec jd{};
    Image image{file};
    if (lgfx_jd_prepare(&jd, read_image, pool.get(), 4096, &image) != JDR_OK || !jd.width || !jd.height ||
        jd.width > 1024 || jd.height > 1024)
        return false;
    int scale = 0;
    while (scale < 3 && (std::min(jd.width, jd.height) >> (scale + 1)) >= side) ++scale;
    image.width  = jd.width >> scale;
    image.height = jd.height >> scale;
    return lgfx_jd_decomp(&jd, tile, scale) == JDR_OK;
}

FILE *companion(const Song &song, const char *extension)
{
    char path[408];
    for (bool artist : {true, false}) {
        if (artist && !song.artist[0]) continue;
        snprintf(path, sizeof(path), "%s%s%s%s.%s", storage::companion_dir, artist ? song.artist : "",
                 artist ? " - " : "", song.title, extension);
        for (char *p = path + sizeof(storage::companion_dir) - 1; *p; ++p)
            if (strchr("/\\:*?\"<>|", *p)) *p = '_';
        if (auto *f = fopen(path, "rb")) return f;
    }
    return nullptr;
}

void process_tracks()
{
    uint32_t loaded = 0, attempted = 0, local_art = 0;
    unsigned attempts   = 0;
    uint32_t last_query = 0, last_status = 0, last_handle = 0;
    int row = -2;
    Lyrics lyrics;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (stopping) return;
        uint32_t now;
        bool online, query, status, ask_handle, request_art = false, timeout = false;
        bool retry = false, streaming_lyrics = false;
        uint32_t id, position;
        Track current;
        {
            Guard guard;
            now    = clock_ms();
            online = connected;
            if (online) publish(now);
            streaming_lyrics = live;
            if (online && art_supported && !art_connected && retries < 3 && int32_t(now - retry_at) >= 0) {
                retry    = true;
                retry_at = now + (3000u << retries++);
            }
            query = refresh || now - last_query >= (track.song.title[0] ? 10000 : 3000);
            if (request.active && now - request.sent >= 1800) finish_request(now);
            const uint32_t interval = request.active ? 250 : (track.playing ? 2000 : 4000);
            status                  = query || query_status || now - last_status >= interval;
            query_status            = false;
            ask_handle = art_connected && (refresh || now - last_handle >= (track.handle[0] ? 10000 : 3000));
            refresh    = false;
            current    = track;
            position   = position_at(now);
            id         = generation;
            if (transfer == Transfer::Receiving && now - requested_at > 8000) {
                timeout       = true;
                art_connected = false;
                retry_at      = now + 1500;
                transfer      = Transfer::Idle;
            }
            if (attempted != id) attempts = 0;
            if (online && art_connected && pixels && jpeg && track.handle[0] && !borrowed && !visible && attempts < 3 &&
                (!attempts || now - requested_at >= 1200 * attempts) && transfer == Transfer::Idle &&
                now - changed_at >= 200) {
                ++attempts;
                attempted = request_id = id;
                transfer               = Transfer::Receiving;
                received = consumed = 0;
                overflow            = false;
                requested_at        = now;
                request_art         = true;
            }
        }
        if (!online) {
            lyrics = {};
            continue;
        }
        if (timeout) esp_avrc_ct_cover_art_disconnect();
        if (retry) esp_avrc_ct_cover_art_connect(art_mtu);
        if (query) {
            esp_avrc_ct_send_metadata_cmd(3, fields);
            last_query = now;
        }
        if (ask_handle) {
            esp_avrc_ct_send_metadata_cmd(6, ESP_AVRC_MD_ATTR_COVER_ART);
            last_handle = now;
        }
        if (status) {
            esp_avrc_ct_send_get_play_status_cmd(4);
            last_status = now;
        }
        if (request_art) {
            const bool sent    = esp_avrc_ct_cover_art_get_linked_thumbnail(current.handle) == ESP_OK;
            const bool decoded = sent && decode(nullptr);
            const auto color   = decoded ? cover_tint() : 0;
            // Wait for the final packet even if the decoder already saw EOI.
            // A late packet from an old song must not start the next JPEG.
            bool ok      = false;
            size_t bytes = 0;
            while (!stopping) {
                {
                    Guard guard;
                    if (!sent || transfer != Transfer::Receiving || clock_ms() - requested_at >= 8000) {
                        bytes = received;
                        ok    = decoded && transfer == Transfer::Ready && id == generation;
                        if (ok) {
                            visible = true;
                            tint    = color;
                            retries = 0;
                        }
                        if (!sent || transfer == Transfer::Ready) transfer = Transfer::Idle;
                        break;
                    }
                }
                vTaskDelay(pdMS_TO_TICKS(4));
            }
            ESP_LOGI(tag, "BT JPEG %u bytes, decoded=%d published=%d attempt=%u", unsigned(bytes), decoded, ok,
                     attempts);
            continue;
        }
        if (loaded != id) {
            {
                Guard guard;
                if (id != generation || now - changed_at < 1500 || transfer == Transfer::Receiving) continue;
                if (streaming_lyrics && visible) {
                    // The phone already supplies both assets. Avoid mounting
                    // FATFS just to look for an optional local copy.
                    loaded = local_art = id;
                }
            }
            lyrics = {};
            if (loaded == id) continue;
            loaded = id;
            row    = -2;
            if (!current.song.title[0] || esp_get_free_heap_size() < 12288 || !media::mount()) {
                local_art = id;
                continue;
            }
            if (FILE *f = companion(current.song, "lrc")) {
                lyrics.load(f);
                fclose(f);
                ESP_LOGI(tag, "TF lyrics: %d cues", lyrics.count);
            }
        }
        bool fallback = false;
        {
            Guard guard;
            fallback = pixels && id == generation && current.song.title[0] && local_art != id && !borrowed &&
                       !visible && transfer == Transfer::Idle && now - changed_at >= 650 &&
                       (!art_connected || !current.handle[0] || attempts >= 3 || !jpeg);
        }
        if (fallback) {
            local_art = id;
            if (FILE *f = companion(current.song, "jpg")) {
                const bool ok = decode(f);
                fclose(f);
                const auto color = ok ? cover_tint() : 0x763947;
                ESP_LOGI(tag, "TF JPEG decoded=%d", ok);
                Guard guard;
                if (id == generation) {
                    visible = ok;
                    tint    = color;
                }
            }
        }
        const int next = lyrics.current(position);
        if (row != next) {
            row                = next;
            char lines[3][192] = {};
            for (int i = 0; i < 3; ++i) {
                const int index = row + i - 1;
                if (index < 0 || index >= lyrics.count) continue;
                const char *line = lyrics.data.get() + lyrics.cues[index].text;
                copy_text(lines[i], sizeof(lines[i]), reinterpret_cast<const uint8_t *>(line), strlen(line));
            }
            Guard guard;
            published  = id;
            has_lyrics = lyrics.count > 0;
            memcpy(lyric_lines, lines, sizeof(lines));
        }
    }
}

void worker(void *)
{
    process_tracks();  // Close TF files and destroy lyric buffers before handing off.
    running = false;
    vTaskDelete(nullptr);
}
}  // namespace

bool playing(bool streaming)
{
    Guard guard;
    if (request.active) return request.play;
    return playback_known ? track.playing : streaming;
}

void request_playback(bool play, uint8_t label)
{
    Guard guard;
    if (!connected) return;
    const auto now = clock_ms();
    track.position = position_at(now);
    track.stamp    = now;
    request        = {true, play, label, now};
    query_status   = true;
}

void cancel_playback(uint8_t label)
{
    Guard guard;
    if (request.active && request.label == label) finish_request(clock_ms());
}

void start(uint16_t *buffer)
{
    if (buffer) pixels = buffer;
    stopping = false;
    if (pixels) {
        auto *storage = heap_caps_malloc(capacity, MALLOC_CAP_32BIT);
        if (storage && esp_ptr_in_iram(storage))
            jpeg = static_cast<uint32_t *>(storage);
        else
            heap_caps_free(storage);
    }
    if (!jpeg) ESP_LOGW(tag, "No space for Bluetooth JPEG");
    // Let the LVGL task (priority 1) finish a scan-synchronised write even
    // when a complete Bluetooth JPEG arrives in the middle of a frame.
    running = true;
    if (xTaskCreatePinnedToCore(worker, "track", 5632, nullptr, tskIDLE_PRIORITY, nullptr, 1) != pdPASS) {
        running = false;
        ESP_LOGE(tag, "Track worker allocation failed");
    }
}

void reserve_local(uint16_t *buffer)
{
    Guard guard;
    pixels   = buffer;
    stopping = true;
}

void *local_scratch()
{
    Guard guard;
    return stopping && !running && !visible && !borrowed ? pixels : nullptr;
}

bool stop()
{
    stopping         = true;
    const auto start = clock_ms();
    while (running && clock_ms() - start < 1500) vTaskDelay(pdMS_TO_TICKS(5));
    if (running) return false;
    {
        Guard guard;
        transfer  = Transfer::Idle;
        connected = art_connected = art_supported = borrowed = false;
        reset(clock_ms());
        pending = {};
        live    = false;
        memset(live_lines, 0, sizeof(live_lines));
    }
    heap_caps_free(const_cast<uint32_t *>(jpeg));
    jpeg = nullptr;
    return true;
}

void event(esp_avrc_ct_cb_event_t id, const esp_avrc_ct_cb_param_t &p)
{
    if (stopping) return;
    const auto now = clock_ms();
    switch (id) {
        case ESP_AVRC_CT_CONNECTION_STATE_EVT: {
            {
                Guard guard;
                connected = p.conn_stat.connected;
                reset(now);
                pending = {};
                live    = false;
                memset(live_lines, 0, sizeof(live_lines));
                art_connected = false;
                art_supported = false;
                retries       = 0;
                transfer      = Transfer::Idle;
            }
            if (p.conn_stat.connected) esp_avrc_ct_send_get_rn_capabilities_cmd(0);
            break;
        }
        case ESP_AVRC_CT_PASSTHROUGH_RSP_EVT: {
            const auto &rsp = p.psth_rsp;
            if (rsp.key_state == ESP_AVRC_PT_CMD_STATE_PRESSED &&
                (rsp.rsp_code == ESP_AVRC_RSP_REJECT || rsp.rsp_code == ESP_AVRC_RSP_NOT_IMPL))
                cancel_playback(rsp.tl);
            break;
        }
        case ESP_AVRC_CT_REMOTE_FEATURES_EVT: {
            const bool supported = p.rmt_feats.tg_feat_flag & ESP_AVRC_FEAT_FLAG_TG_COVER_ART;
            ESP_LOGI(tag, "AVRCP peer cover art=%d", supported);
            Guard guard;
            art_supported = supported;
            retry_at      = now;
            break;
        }
        case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT: {
            auto mask = p.get_rn_caps_rsp.evt_set;
            ESP_LOGI(tag, "AVRCP notifications 0x%x", mask.bits);
            for (auto type : {ESP_AVRC_RN_TRACK_CHANGE, ESP_AVRC_RN_PLAY_STATUS_CHANGE, ESP_AVRC_RN_PLAY_POS_CHANGED})
                if (esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST, &mask, type)) subscribe(type);
            break;
        }
        case ESP_AVRC_CT_CHANGE_NOTIFY_EVT: {
            const auto type   = esp_avrc_rn_event_ids_t(p.change_ntf.event_id);
            const auto &value = p.change_ntf.event_parameter;
            {
                Guard guard;
                if (type == ESP_AVRC_RN_TRACK_CHANGE)
                    refresh = true;
                else if (type == ESP_AVRC_RN_PLAY_STATUS_CHANGE) {
                    playback_report(value.playback, now, unknown);
                    query_status = true;
                } else if (type == ESP_AVRC_RN_PLAY_POS_CHANGED) {
                    if (!request.active) {
                        track.position = value.play_pos;
                        track.stamp    = now;
                    }
                } else
                    return;
            }
            subscribe(type);
            break;
        }
        case ESP_AVRC_CT_PLAY_STATUS_RSP_EVT: {
            Guard guard;
            const auto &s = p.play_status_rsp;
            if (s.song_length && s.song_length != unknown) track.duration = s.song_length;
            playback_report(s.play_status, now, s.song_position);
            break;
        }
        case ESP_AVRC_CT_METADATA_RSP_EVT:
            attribute(p.meta_rsp.attr_id, p.meta_rsp.attr_text, p.meta_rsp.attr_length, now);
            break;
        case ESP_AVRC_CT_COVER_ART_STATE_EVT: {
            ESP_LOGI(tag, "Cover connection=%d reason=%d", int(p.cover_art_state.state), int(p.cover_art_state.reason));
            Guard guard;
            art_connected = p.cover_art_state.state == ESP_AVRC_COVER_ART_CONNECTED;
            if (!art_connected) {
                retry_at = now + 1500;
                if (transfer == Transfer::Receiving) transfer = Transfer::Idle;
                memset(track.handle, 0, sizeof(track.handle));
                memset(pending.handle, 0, sizeof(pending.handle));
            }
            refresh = true;
            break;
        }
        case ESP_AVRC_CT_COVER_ART_DATA_EVT:
            receive(p);
            break;
        default:
            break;
    }
}

View snapshot()
{
    Guard guard;
    View view;
    if (published == generation) {
        view.lyrics = has_lyrics;
        memcpy(view.lines, lyric_lines, sizeof(lyric_lines));
    }
    view.song     = track.song;
    view.duration = track.duration;
    view.timed    = track.position != unknown;
    if (live && (!view.lyrics || !view.timed)) {
        view.lyrics = view.live = true;
        memcpy(view.lines, live_lines, sizeof(live_lines));
    }
    if (view.timed) view.position = position_at(clock_ms());
    borrowed = visible;
    if (visible) {
        view.tint  = tint;
        view.cover = pixels;
    }
    return view;
}
}  // namespace now_playing
