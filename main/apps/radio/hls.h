#pragma once
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstdlib>
#include <atomic>
#include <cstring>

// The downloader owns the HTTP client after startup. Keep the URL,
// the next sequence number and a partial TS packet, independent of segment size.
struct Hls {
    char playlist[256] = {};
    uint64_t next      = 0;
    int pid = -1, cc = -1;
    unsigned skip = 0, pending = 0;
    uint8_t packet[188];
    bool last = false, started = false;

    bool cancelled() const
    {
        return stopping.load();
    }
    std::atomic<bool> stopping{false};

    static bool request(esp_http_client_handle_t client, const char *url)
    {
        esp_http_client_close(client);
        esp_http_client_set_timeout_ms(client, 2400);
        if (esp_http_client_set_url(client, url) != ESP_OK) return false;
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (esp_http_client_open(client, 0) == ESP_OK && esp_http_client_fetch_headers(client) >= 0 &&
                esp_http_client_get_status_code(client) == 200)
                return true;
            esp_http_client_close(client);
        }
        return false;
    }

    bool resolve(char *out, size_t cap, const char *uri) const
    {
        if (!strncmp(uri, "http://", 7)) return strlcpy(out, uri, cap) < cap;
        if (strstr(uri, "://") || !strncmp(uri, "//", 2)) return false;
        const char *host_end = strchr(playlist + 7, '/');
        if (!host_end) return false;
        const char *base = host_end;
        if (*uri != '/') {
            for (const char *p = host_end; *p && *p != '?'; ++p)
                if (*p == '/') base = p + 1;
        }
        size_t n = base - playlist;
        if (n >= cap) return false;
        memcpy(out, playlist, n);
        return strlcpy(out + n, uri, cap - n) < cap - n;
    }

    // Read a bounded media playlist line by line. Start behind the live edge
    // so the next segment is already published by the time it is needed.
    int select(esp_http_client_handle_t client, char *url, size_t cap)
    {
        char line[320], block[256];
        unsigned used = 0;
        uint64_t seq  = 0;
        bool header = false, chosen = false, end = false;
        for (int blocks = 0; blocks < 128; ++blocks) {
            int n = esp_http_client_read(client, block, sizeof(block));
            if (n < 0) return -3;
            for (int i = 0; i < (n ? n : 1); ++i) {
                char c = n ? block[i] : '\n';
                if (c == '\r') continue;
                if (c != '\n') {
                    if (!c || used >= sizeof(line) - 1) return -1;
                    line[used++] = c;
                    continue;
                }
                line[used] = 0;
                used       = 0;
                if (!*line) continue;
                if (!strcmp(line, "#EXTM3U"))
                    header = true;
                else if (!strncmp(line, "#EXT-X-MEDIA-SEQUENCE:", 22))
                    seq = strtoull(line + 22, nullptr, 10);
                else if (!strcmp(line, "#EXT-X-ENDLIST"))
                    end = true;
                else if (!strncmp(line, "#EXT-X-KEY:", 11) || !strncmp(line, "#EXT-X-MAP:", 11) ||
                         !strncmp(line, "#EXT-X-STREAM-INF:", 18) || !strncmp(line, "#EXT-X-BYTERANGE:", 17))
                    return -1;
                else if (*line != '#') {
                    if (!header || seq == UINT64_MAX) return -1;
                    if (!chosen && (!started || seq >= next)) {
                        if (!resolve(url, cap, line)) return -1;
                        next   = seq + 1;
                        chosen = true;
                    }
                    ++seq;
                }
            }
            if (!n) {
                if (!header) return -1;
                last = end && seq == next;
                return chosen ? 1 : end ? 0 : 2;
            }
        }
        return -1;
    }

    int segment(esp_http_client_handle_t client)
    {
        if (last) return 0;
        char url[384];
        for (int tries = 0; tries < 6 && !cancelled(); ++tries) {
            if ((started || tries) && !request(client, playlist)) return -3;
            int status = select(client, url, sizeof(url));
            if (status <= 0) return status;
            if (status == 2) {
                vTaskDelay(pdMS_TO_TICKS(350));
                continue;
            }
            if (!request(client, url)) return -3;
            started = true;
            pid = cc = -1;
            skip = pending = 0;
            ESP_LOGI("radio", "HLS segment %llu", (unsigned long long)(next - 1));
            return 1;
        }
        return -3;
    }

    // MPEG audio and ADTS AAC use audio PES stream IDs 0xc0..0xdf. Select
    // the first audio PID and discard adaptation fields, PSI, video and ID3.
    int payload(uint8_t *out)
    {
        const uint8_t *p = packet;
        if (p[0] != 0x47 || (p[1] & 0x80) || (p[3] & 0xc0)) return -1;
        if (!(p[3] & 0x10)) return 0;
        int id = ((p[1] & 31) << 8) | p[2];
        if (pid >= 0 && pid != id) return 0;
        unsigned at = 4;
        if (p[3] & 0x20) at += 1 + p[4];
        if (at > 188) return -1;
        if (p[1] & 0x40) {
            if (at + 9 > 188 || p[at] || p[at + 1] || p[at + 2] != 1 || (p[at + 3] & 0xe0) != 0xc0) return 0;
            pid  = id;
            skip = 9 + p[at + 8];
        }
        if (pid != id) return 0;
        int counter = p[3] & 15;
        if (cc == counter) return 0;
        if (cc >= 0 && counter != ((cc + 1) & 15)) {
            pid = cc = -1;
            return 0;
        }
        cc            = counter;
        unsigned drop = std::min(skip, 188 - at);
        skip -= drop;
        at += drop;
        memcpy(out, p + at, 188 - at);
        return 188 - at;
    }

    int read(esp_http_client_handle_t client, uint8_t *out, size_t room)
    {
        int written = 0;
        while (room >= 184 && !cancelled()) {
            int n = esp_http_client_read(client, reinterpret_cast<char *>(packet + pending), 188 - pending);
            if (n == -ESP_ERR_HTTP_EAGAIN && written) break;
            if (n < 0) return n;
            if (!n) {
                if (pending) return -1;
                if (written || last) return written;
                if (pid < 0) return -1;
                int status = segment(client);
                if (status <= 0) return status;
                esp_http_client_set_timeout_ms(client, 500);
                continue;
            }
            pending += n;
            if (pending < 188) continue;
            pending  = 0;
            int size = payload(out + written);
            if (size < 0) return -1;
            written += size;
            room -= size;
        }
        return written;
    }
};
