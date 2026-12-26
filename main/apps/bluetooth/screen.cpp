#include "deck_config.h"
#include "ui/context.h"

namespace deck {
extern lv_font_t song_title, song_body, song_lyric;

const char *bluetooth_state()
{
    if (local::resuming()) return pick("蓝牙 ...", "Bluetooth ...");
    if (!bt.output) return pick("音频模块未就绪", "Audio unavailable");
    switch (bt.state) {
        case music::State::Playing:
            return pick("正在播放", "Playing");
        case music::State::Connected:
            return pick("已连接", "Connected");
        case music::State::Pairing:
            if (bt.pairing == music::Pairing::Connecting) return pick("连接中…", "Connecting…");
            if (bt.pairing == music::Pairing::Resetting) return pick("重配中…", "Resetting…");
            if (bt.pairing == music::Pairing::Ready) return pick("可配对", "Ready to pair");
            if (bt.pairing == music::Pairing::Failed) return pick("配对失败", "Pairing failed");
            return pick("等待配对", "Pairing");
        default:
            return pick("蓝牙初始化失败", "Bluetooth error");
    }
}

// A fixed 8x8 ordered screen gives 64 intermediate steps per RGB565 level.
// The same threshold for all channels keeps neutral grey pixels neutral.
// Tile origin is always (0,0), even for tiny scrolling-text invalidations.
void player_background()
{
    static constexpr uint8_t bayer[8][8] = {{0, 48, 12, 60, 3, 51, 15, 63}, {32, 16, 44, 28, 35, 19, 47, 31},
                                            {8, 56, 4, 52, 11, 59, 7, 55},  {40, 24, 36, 20, 43, 27, 39, 23},
                                            {2, 50, 14, 62, 1, 49, 13, 61}, {34, 18, 46, 30, 33, 17, 45, 29},
                                            {10, 58, 6, 54, 9, 57, 5, 53},  {42, 26, 38, 22, 41, 25, 37, 21}};
    static lv_image_dsc_t strip{};
    static uint32_t last = UINT32_MAX;
    static auto *pixels  = static_cast<uint16_t *>(lv_malloc(8 * 240 * sizeof(uint16_t)));
    if (!pixels) {
        rrect(0, 0, 320, 240, track.tint);
        return;
    }
    if (last != track.tint) {
        last                = track.tint;
        strip.header.magic  = LV_IMAGE_HEADER_MAGIC;
        strip.header.cf     = LV_COLOR_FORMAT_RGB565;
        strip.header.w      = 8;
        strip.header.h      = 240;
        strip.header.stride = 16;
        strip.data_size     = 240 * 16;
        strip.data          = reinterpret_cast<const uint8_t *>(pixels);
        for (int y = 0; y < 240; ++y) {
            auto level = [y](int shift, int bottom, int max) {
                const int top = (last >> shift) & 255;
                return ((top * (239 - y) + bottom * y) * max * 64 + 30472) / (239 * 255);
            };
            const int r = level(16, 16, 31), g = level(8, 16, 63), b = level(0, 18, 31);
            for (int x = 0; x < 8; ++x) {
                const int d       = bayer[y % 8][x];
                pixels[y * 8 + x] = (((r + d) >> 6) << 11) | (((g + d) >> 6) << 5) | ((b + d) >> 6);
            }
        }
    }
    lv_draw_image_dsc_t draw;
    lv_draw_image_dsc_init(&draw);
    draw.tile = 1;
    draw.src  = &strip;
    lv_area_t bounds{0, 0, 319, 239};
    lv_draw_image(layer, &draw, &bounds);
}

// Each text lane scrolls independently. Hold both ends, then return to the
// beginning. Redraw only a moving lane, leaving the art and controls alone.
struct Lane {
    int x = 0, y = 0, width = 0, offset = 0, travel = 0;
    uint32_t start        = 0;
    const char *value     = nullptr;
    const lv_font_t *font = nullptr;
    uint8_t opacity       = 0;

    void set(int left, int center, int w, const char *str, const lv_font_t *face, uint8_t alpha)
    {
        x       = left;
        y       = center;
        width   = w;
        font    = face;
        value   = str;
        opacity = alpha;
        travel  = std::max(0, text_width(str, face) - w);
        start   = now_ms;
        offset  = 0;
    }

    void step(bool line = false)
    {
        if (!travel) return;
        const int hold     = line ? 400 : 950;
        const int duration = line ? std::clamp(travel * 16, 300, 3400) : travel * 28;
        const int elapsed  = (now_ms - start) % (duration + hold + 1200);
        const int next     = travel * std::clamp(elapsed - hold, 0, duration) / duration;
        if (next == offset) return;
        offset = next;
        invalidate(x, y - font->line_height / 2, width, font->line_height);
    }

    void draw() const
    {
        if (!value || !*value || !visible(x, y - 16, width, 32)) return;
        const int top = y - font->line_height / 2;
        const lv_area_t box{x, top, x + width - 1, top + font->line_height - 1};
        const auto saved = layer->_clip_area;
        const lv_area_t clip{std::max(saved.x1, box.x1), std::max(saved.y1, box.y1), std::min(saved.x2, box.x2),
                             std::min(saved.y2, box.y2)};
        if (clip.x1 > clip.x2 || clip.y1 > clip.y2) return;
        layer->_clip_area = clip;
        text(x - offset, width + travel + 2, y, value, font, W, LV_TEXT_ALIGN_LEFT, opacity);
        layer->_clip_area = saved;
    }
};
Lane title_lane, artist_lane, previous_lane, current_lane, next_lane;

void set_track_text(bool song, bool lyrics)
{
    const auto &info = track.song;
    if (song) {
        const int x       = ui.lyrics ? 54 : 156;
        const char *title = info.title[0] ? info.title : pick("蓝牙音箱", "Bluetooth");
        const bool latin  = std::all_of(title, title + strlen(title), [](unsigned char c) { return c < 128; });
        const bool fit    = latin && text_width(title, &song_title) > 308 - x && text_width(title, FD20) <= 308 - x;
        title_lane.set(x, ui.lyrics ? 21 : 44, 308 - x, title, fit ? FD20 : &song_title, 255);
        artist_lane.set(x, ui.lyrics ? 45 : 73, 308 - x, info.artist, &song_body, 201);
    }
    if (!lyrics && !song) return;
    previous_lane = current_lane = next_lane = {};
    if (!track.lyrics || (!track.live && !track.timed)) {
        const char *album = strcmp(info.title, info.album) ? info.album : "";
        if (ui.lyrics) {
            current_lane.set(14, 96, 292,
                             track.lyrics ? pick("等待手机同步进度", "Waiting for sync")
                                          : pick("等待同步歌词", "Waiting for lyrics"),
                             &song_lyric, 229);
            next_lane.set(14, 128, 292, album, &song_body, 155);
        } else {
            current_lane.set(156, 108, 152, album, &song_lyric, 204);
        }
    } else if (ui.lyrics) {
        previous_lane.set(14, 71, 292, track.lines[0], &song_body, 134);
        current_lane.set(14, 101, 292, track.lines[1], &song_title, 255);
        next_lane.set(14, 133, 292, track.lines[2], &song_lyric, 158);
    } else {
        current_lane.set(156, 108, 152, track.lines[1], &song_lyric, 255);
        next_lane.set(156, 131, 152, track.lines[track.live ? 0 : 2], &song_body, 143);
    }
}

void draw_track(bool playing)
{
    if (ui.lyrics)
        draw_art(12, 12, 32, track.cover);
    else {
        draw_art(10, 9, 130, track.cover);
        char label[sizeof(LV_SYMBOL_BLUETOOTH "  ") + sizeof(deck_config::device_name)];
        snprintf(label, sizeof(label), LV_SYMBOL_BLUETOOTH "  %s", deck_config::device_name);
        tl(156, 17, label, &lv_font_montserrat_12, W, 204);
    }
    title_lane.draw();
    artist_lane.draw();
    previous_lane.draw();
    current_lane.draw();
    next_lane.draw();
    progress(12, 151, 296, track.duration ? float(track.position) / track.duration : 0.f);
    char timer[16];
    auto stamp = [&timer](uint32_t ms) {
        snprintf(timer, sizeof(timer), "%u:%02u", unsigned(ms / 60000), unsigned(ms / 1000 % 60));
        return timer;
    };
    tl(12, 167, track.timed ? stamp(track.position) : "--:--", F11, W, 194);
    tr(308, 167, track.duration ? stamp(track.duration) : "--:--", F11, W, 194);
    if (ui.volume)
        volume_panel(bt.volume);
    else
        controls({LV_SYMBOL_PREV, pick("长按:音量", "Hold: Volume")},
                 {playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, menu_hint()},
                 {LV_SYMBOL_NEXT, ui.lyrics ? pick("长按:封面", "Hold: Cover") : pick("长按:歌词", "Hold: Lyrics")});
}

bool has_song()
{
    return bt.remote && (track.song.title[0] || track.song.artist[0] || track.song.album[0] || track.cover);
}

void draw_bt()
{
    const bool playing = bt.state == music::State::Playing;
    if (has_song()) {
        draw_track(playing);
        return;
    }
    app_title(0, menu_art::apps[0].title.get(), menu_art::apps[0].subtitle.get());
    tl(156, 110, bluetooth_state(), F15, W);
    char info[32];
    snprintf(info, sizeof(info), "SBC · %lu Hz", (unsigned long)bt.hz);
    tl(156, 133, bt.state == music::State::Pairing ? pick("在手机蓝牙中选择设备", "Pair on your phone") : info, F11, W,
       191);
    if (playing) eq_bars(15, 163, W, now_ms * .001f, true);
    tl(playing ? 35 : 14, 163, deck_config::device_name, F13, W, 192);
    snprintf(info, sizeof(info), pick("音量 %d", "Vol %d"), bt.volume);
    tr(306, 163, info, F13, W, 198);
    if (ui.volume)
        volume_panel(bt.volume);
    else if (bt.remote)
        playback_controls(playing, menu_hint());
    else {
        const bool can_pair = bt.state == music::State::Pairing && bt.pairing != music::Pairing::Connecting &&
                              bt.pairing != music::Pairing::Resetting;
        controls({LV_SYMBOL_MINUS, pick("降低音量", "Volume down")}, {LV_SYMBOL_HOME, pick("菜单", "Home")},
                 {LV_SYMBOL_PLUS, can_pair ? pick("长按:重配", "Hold: Re-pair") : pick("提高音量", "Volume up")});
    }
}

void tick_bluetooth(uint32_t now)
{
    music::service_reconnect(now);
    const auto next     = music::status();
    const bool had_song = has_song();
    const auto view     = now_playing::snapshot();
    const bool metadata = strcmp(view.song.title, track.song.title) || strcmp(view.song.artist, track.song.artist);
    const bool cover    = view.cover != track.cover;
    const bool tint     = view.tint != track.tint;
    const bool words    = view.lyrics != track.lyrics || view.live != track.live || view.timed != track.timed ||
                       strcmp(view.song.album, track.song.album) || memcmp(view.lines, track.lines, sizeof(view.lines));
    const bool time          = view.duration != track.duration || view.position / 1000 != track.position / 1000;
    track                    = view;
    const bool state_changed = bt.state != next.state || bt.output != next.output || bt.remote != next.remote ||
                               bt.hz != next.hz || bt.pairing != next.pairing;
    const bool vol_changed = bt.volume != next.volume;
    bt                     = next;
    if (!bt.remote) ui.lyrics = false;
    const bool song = has_song();
    set_track_text(metadata || had_song != song, words);
    if (had_song != song || (song && (metadata || tint || cover))) {
        if (!bt.remote) ui.volume = false;
        invalidate_all();
    } else if (!song && state_changed) {
        if (!bt.remote && ui.volume) {
            ui.volume = false;
            reveal(0, true);
        } else {
            invalidate(153, 94, 167, 50);
            invalidate(12, 150, 296, 26);
            invalidate(0, 179, 320, 41);
            invalidate(0, 220, 320, 20);
        }
    } else if (song && !ui.volume) {
        if (words) {
            if (ui.lyrics) {
                invalidate(12, 60, 296, 57);
                invalidate(12, 120, 296, 24);
            } else
                invalidate(155, 94, 154, 49);
        }
        if (time) invalidate(12, 150, 296, 26);
        if (state_changed) invalidate_controls(1);
        title_lane.step();
        artist_lane.step();
        previous_lane.step(true);
        current_lane.step(true);
        next_lane.step(true);
    } else if (vol_changed) {
        if (ui.volume)
            invalidate_volume_panel();
        else
            invalidate(225, 150, 85, 25);
    }
    if (bt.state == music::State::Playing) {
        music::spectrum(bands);
        if (!song && !ui.volume) invalidate(14, 155, 14, 16);
    }
    lights::bluetooth(now, bt.state, bands);
}
}  // namespace deck
