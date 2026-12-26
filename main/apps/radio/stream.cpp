#include "storage/paths.h"
#include "media/pipeline.h"
#include "esp_http_client.h"
#include "esp_memory_utils.h"
#include "hls.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include "esp_heap_caps.h"

namespace media {
namespace {
esp_http_client_handle_t stream;
std::unique_ptr<Hls> hls;
// Classic BT releases this word-only IRAM when its JPEG worker stops. A
// single producer publishes packed words. Only the audio task consumes them.
struct Download {
    static constexpr unsigned capacity = 12288;
    volatile uint32_t *words           = nullptr;
    std::atomic<unsigned> head{0}, tail{0};
    std::atomic<int> done{0};
    std::atomic<bool> cancel{false};
    bool active = false;

    static void run(void *arg)
    {
        auto &q = *static_cast<Download *>(arg);
        uint8_t raw[752];
        unsigned offset = 0, retries = 0;
        uint32_t word = 0;
        int result    = 1;
        esp_http_client_set_timeout_ms(stream, 500);
        while (!q.cancel.load()) {
            if (offset - q.tail.load() > capacity - sizeof(raw) - 4) {
                vTaskDelay(pdMS_TO_TICKS(5));
                continue;
            }
            int n = hls ? hls->read(stream, raw, sizeof(raw))
                        : esp_http_client_read(stream, reinterpret_cast<char *>(raw), sizeof(raw));
            if (n == -ESP_ERR_HTTP_EAGAIN && ++retries < 8) continue;
            if (n <= 0) {
                if (n < 0) result = network_error;
                break;
            }
            retries = 0;
            for (int i = 0; i < n; ++i) {
                word |= uint32_t(raw[i]) << (8 * (offset & 3));
                if ((++offset & 3) == 0) {
                    q.words[((offset - 4) % capacity) / 4] = word;
                    word                                   = 0;
                }
            }
            q.head.store(offset & ~3U);
        }
        if (offset & 3) q.words[(offset % capacity) / 4] = word;
        q.head.store(offset);
        q.done.store(result);
        vTaskDelete(nullptr);
    }

    bool start()
    {
        words = static_cast<uint32_t *>(heap_caps_malloc(capacity, MALLOC_CAP_32BIT));
        if (!words || !esp_ptr_in_iram(const_cast<uint32_t *>(words))) return false;
        active = xTaskCreatePinnedToCore(run, "radio_rx", 5120, this, 5, nullptr, 0) == pdPASS;
        return active;
    }

    int take(uint8_t *dest, unsigned room, bool spare)
    {
        unsigned offset = tail.load();
        int status      = done.load();
        unsigned count  = std::min(room, head.load() - offset);
        if (!count) {
            if (status) return status < 0 ? status : 0;
            if (!spare) vTaskDelay(pdMS_TO_TICKS(5));
            return -ESP_ERR_HTTP_EAGAIN;
        }
        for (unsigned i = 0; i < count; ++i, ++offset) dest[i] = words[(offset % capacity) / 4] >> (8 * (offset & 3));
        tail.store(offset);
        return count;
    }

    ~Download()
    {
        cancel.store(true);
        if (hls) hls->stopping.store(true);
        while (active && !done.load()) vTaskDelay(pdMS_TO_TICKS(5));
        heap_caps_free(const_cast<uint32_t *>(words));
    }
};
std::unique_ptr<Download> download;
}  // namespace

bool streaming()
{
    return stream != nullptr;
}

int receive_stream(uint8_t *out, unsigned count, bool spare)
{
    return download->take(out, count, spare);
}

void close_stream()
{
    // Join the download task before destroying its HLS and HTTP state.
    download.reset();
    hls.reset();
    if (stream) esp_http_client_cleanup(stream);
    stream = nullptr;
}

bool station(local::Status &s, int step, void (*on_connecting)())
{
    if (!mount()) return fail(s, "Insert FAT32 TF card");
    FILE *cfg = fopen(storage::radio_config, "r");
    if (!cfg) return fail(s, "Missing RADIO.TXT");
    char ssid[36], password[68], url[256];
    auto line = [cfg](char *dest, int size) {
        if (!fgets(dest, size, cfg)) return false;
        dest[strcspn(dest, "\r\n")] = 0;
        return true;
    };
    bool ok       = line(ssid, sizeof(ssid)) && line(password, sizeof(password));
    int count     = 0;
    long start    = ftell(cfg);
    auto next_url = [&]() {
        while (line(url, sizeof(url))) {
            if (!feof(cfg) && strlen(url) == sizeof(url) - 1) {
                int c;
                do {
                    c = fgetc(cfg);
                } while (c != '\n' && c != EOF);
                continue;
            }
            if (!strncmp(url, "http://", 7) && url[7]) return true;
        }
        return false;
    };
    if (ok)
        while (next_url()) ++count;
    if (count && !fseek(cfg, start, SEEK_SET)) {
        s.station = (s.station + step + count) % count;
        for (int i = 0; ok && i <= s.station; ++i) ok = next_url();
    } else
        ok = false;
    fclose(cfg);
    if (!ok) {
        s.station = 0;
        return fail(s, "Need HTTP URL");
    }
    on_connecting();
    if (!connect_wifi(ssid, password)) {
        leave_radio();
        return fail(s, "Check 2.4 GHz Wi-Fi");
    }
    esp_http_client_config_t http{};
    http.url         = url;
    http.timeout_ms  = 3000;
    http.buffer_size = 1024;
    stream           = esp_http_client_init(&http);
    if (!stream || !prepare_buffer()) return fail(s, "Audio buffer failed");
    esp_http_client_set_header(stream, "Icy-MetaData", "0");
    if (!Hls::request(stream, url)) return fail(s, "Station offline");
    if (strcasestr(url, ".m3u8")) {
        hls.reset(new (std::nothrow) Hls{});
        if (!hls) return fail(s, "Audio buffer failed");
        strlcpy(hls->playlist, url, sizeof(hls->playlist));
        int result = hls->segment(stream);
        if (result <= 0) return fail(s, result == network_error ? "Station read failed" : "Unsupported HLS");
    }
    download.reset(new (std::nothrow) Download);
    if (!download || !download->start()) return fail(s, "Audio buffer failed");
    for (int wait = 0; wait < 300 && download->head.load() < 10400 && !download->done.load(); ++wait)
        vTaskDelay(pdMS_TO_TICKS(5));
    const int first = decode(s);
    if (first == no_memory) return fail(s, "Audio buffer failed");
    if (first == network_error) return fail(s, "Station read failed");
    if (first <= 0) return fail(s, "Stream / format error");
    s.elapsed = 0;
    describe_stream(s, bool(hls));
    return true;
}
}  // namespace media
