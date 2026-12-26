#include "ui/context.h"

namespace deck {
bool browser_changed(const local::Status &a, const local::Status &b)
{
    return b.browser.preview != a.browser.preview || b.browser.nested != a.browser.nested ||
           b.browser.cursor != a.browser.cursor || b.browser.count != a.browser.count ||
           strcmp(b.browser.folder, a.browser.folder) || a.rate != b.rate ||
           memcmp(b.browser.items, a.browser.items, sizeof(a.browser.items)) != 0;
}

bool status_changed(const local::Status &a, const local::Status &b)
{
    return browser_changed(a, b) || a.source != b.source || a.source_error != b.source_error || a.page != b.page ||
           a.active != b.active || a.recording != b.recording || a.confirm != b.confirm || a.gain != b.gain ||
           a.view != b.view || a.frequency != b.frequency || a.station != b.station || a.duration != b.duration ||
           strcmp(a.name, b.name) || strcmp(a.message, b.message);
}

void invalidate_page_change(const local::Status &a, const local::Status &b)
{
    if (a.page != b.page && a.page != Count) {
        reveal();
        return;
    }
    switch (ui.page) {
        case Player: {
            const bool meta = b.browser.preview != a.browser.preview ||
                              strcmp(a.browser.folder, b.browser.folder) != 0 || a.browser.count != b.browser.count ||
                              memcmp(a.browser.items, b.browser.items, sizeof(a.browser.items)) != 0 ||
                              a.rate != b.rate;
            if (a.browser.preview && b.browser.preview && (meta || a.browser.cursor != b.browser.cursor)) {
                invalidate_all();
                break;
            }
            if (a.page == Count || a.browser.nested != b.browser.nested) {
                invalidate_all();
                break;
            }
            if (meta || a.browser.first() != b.browser.first()) {
                if (a.browser.preview != b.browser.preview)
                    reveal(1, !b.browser.preview);
                else if (a.browser.count != b.browser.count || strcmp(a.browser.folder, b.browser.folder))
                    invalidate_all();
                else
                    invalidate(8, 6, 304, 171);
                break;
            }
            if (a.browser.cursor != b.browser.cursor) {
                const int old_row = a.browser.row();
                const int new_row = b.browser.row();
                if (old_row <= new_row) {
                    invalidate(8, 47 + 31 * old_row - 16, 304, 33);
                    invalidate(8, 47 + 31 * new_row - 16, 304, 33);
                } else {
                    invalidate(8, 47 + 31 * new_row - 16, 304, 33);
                    invalidate(8, 47 + 31 * old_row - 16, 304, 33);
                }
                invalidate(240, 8, 68, 20);
            }
            if (b.browser.preview) {
                if (a.active != b.active) {
                    invalidate(153, 64, 160, 22);
                    invalidate(132, 178, 56, 58);
                }
                if (a.duration != b.duration) invalidate(12, 152, 296, 26);
            } else if (strcmp(a.message, b.message) != 0) {
                if (b.browser.count)
                    invalidate(12, 160, 296, 20);
                else
                    invalidate(150, 94, 169, 56);
            }
            break;
        }
        case Recorder: {
            const bool state_changed = a.recording != b.recording || (a.recording && a.active != b.active);
            if (a.confirm != b.confirm) {
                reveal(1, !b.confirm);
                break;
            }
            if (state_changed) {
                invalidate(192, 8, 116, 28);
                invalidate(12, 61, 184, 40);
                invalidate(12, 102, 296, 48);
                invalidate(12, 153, 296, 23);
                invalidate(0, 179, 320, 41);
                invalidate(0, 220, 320, 20);
            }
            if (a.source != b.source || a.source_error != b.source_error) invalidate(60, 35, 180, 18);
            if (a.gain != b.gain) invalidate(210, 68, 100, 28);
            if (strcmp(a.name, b.name) != 0 || strcmp(a.message, b.message) != 0) invalidate(12, 154, 260, 20);
            break;
        }
        case Spectrum: {
            if (a.view != b.view) {
                invalidate_all();
                break;
            }
            if (a.source != b.source || a.source_error != b.source_error) {
                invalidate(60, 35, 180, 18);
            }
            if (a.active != b.active) {
                invalidate(220, 10, 90, 24);
                invalidate(132, 178, 56, 58);
            }
            break;
        }
        case Monitor: {
            if (a.source != b.source || a.source_error != b.source_error) invalidate(60, 35, 180, 18);
            if (a.active != b.active) {
                invalidate(217, 8, 93, 26);
                invalidate(35, 75, 270, 60);
                invalidate_controls(1);
            }
            break;
        }
        case Generator: {
            if (a.frequency != b.frequency) invalidate(12, 62, 190, 38);
            if (a.view != b.view) invalidate(60, 35, 180, 18);
            if (a.active != b.active) {
                invalidate(217, 8, 93, 26);
                invalidate(14, 106, 292, 59);
                invalidate_controls(1);
            }
            break;
        }
        case Loop: {
            if (a.view != b.view) invalidate(60, 35, 180, 18);
            if (a.active != b.active || strcmp(a.message, b.message) != 0) {
                invalidate(24, 68, 96, 96);
                invalidate(139, 70, 173, 66);
                invalidate_controls(1);
            }
            break;
        }
        case Radio: {
            if (a.station != b.station) {
                invalidate_all();
            } else if (a.active != b.active || strcmp(a.message, b.message) != 0) {
                invalidate(153, 92, 160, 50);
                invalidate(12, 150, 296, 26);
                invalidate_controls(1);
            }
            break;
        }
        default:
            invalidate_all();
            break;
    }
}

void tick_local(uint32_t now)
{
    auto next = local::status();
    if (next.page == Count && !next.message[0]) return;
    if (next.page != ui.page && next.page != Count) return;
    const bool changed = status_changed(sound, next);
    if (changed) {
        if (ui.page == Player && !next.browser.preview) ui.volume = false;
        invalidate_page_change(sound, next);
        if (motion::active()) {
            sound = next;
            return;
        }
    }
    if (next.volume != sound.volume) {
        if (ui.volume) {
            motion::adjust_volume(next.volume);
            invalidate(220, 62, 52, 32);
        } else if (ui.page == Monitor)
            invalidate(12, 154, 296, 24);
        else if (ui.page == Radio)
            invalidate(153, 124, 160, 22);
    }
    sound = next;

    if ((ui.page == Spectrum && !sound.active) || (ui.page == Player && sound.active && sound.browser.preview))
        music::fft(sound.signal, bands);
    if (ui.page == Radio && sound.active && lights::preview().mode == lights::Follow) music::fft(sound.signal, bands);
    lights::audio(now, sound, bands, accent(ui.page));

    if (ui.volume || sound.confirm) return;
    switch (ui.page) {
        case Player:
            if (sound.browser.preview && sound.active && ui.last_tenths != int(sound.elapsed / 100)) {
                ui.last_tenths = int(sound.elapsed / 100);
                invalidate(12, 152, 296, 26);
            }
            break;
        case Recorder:
            if (sound.recording && sound.active) {
                invalidate(14, 103, 292, 46);
                if (ui.last_tenths != int(sound.elapsed / 100)) {
                    ui.last_tenths = int(sound.elapsed / 100);
                    invalidate(12, 61, 184, 40);
                }
            }
            break;
        case Radio:
            if (sound.active) invalidate(13, 154, 14, 19);
            break;
        case Spectrum:
            if (!sound.active) {
                if (sound.view == 2)
                    invalidate(35, 75, 270, 60);
                else if (sound.view == 1)
                    invalidate(14, 72, 292, 70);
                else
                    invalidate(14, 61, 292, 68);
            }
            break;
        case Monitor:
            if (sound.active) invalidate(35, 75, 270, 60);
            break;
        case Generator:
            if (sound.active) invalidate(14, 106, 292, 60);
            break;
        case Loop:
            if (sound.active) invalidate(24, 68, 96, 96);
            break;
        default:
            break;
    }
}
}  // namespace deck
