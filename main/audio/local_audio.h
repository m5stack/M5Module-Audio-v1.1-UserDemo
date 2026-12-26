#pragma once
#include "deck_config.h"
#include "ui/deck.h"
#include "board/audio_out.h"

namespace local {
constexpr int frequencies[] = {50, 100, 220, 440, 880, 1000, 2000, 5000, 10000};
constexpr bool uses_mic(deck::Page page)
{
    return page == deck::Recorder || page == deck::Monitor || page == deck::Spectrum;
}
enum class Kind : uint8_t { File, Folder, Wav, Mp3, Aac, M4a };
inline const char *audio_label(Kind kind)
{
    switch (kind) {
        case Kind::Wav:
            return "WAV";
        case Kind::Mp3:
            return "MP3";
        case Kind::Aac:
            return "AAC";
        case Kind::M4a:
            return "M4A";
        default:
            return nullptr;
    }
}

struct Entry {
    char label[72] = {};
    Kind kind      = Kind::File;
};
struct Browser {
    static constexpr int rows = 4;
    Entry items[rows]         = {};
    char folder[64]           = "TF";
    int cursor = 0, count = 0;
    bool nested = false, preview = false;
    // Keep the next item visible and pin the window at both directory ends.
    int first() const
    {
        const int target = cursor - (rows - 2);
        if (count <= rows || target <= 0) return 0;
        return target < count - rows ? target : count - rows;
    }
    int row() const
    {
        return cursor - first();
    }
    const Entry &current() const
    {
        return items[row()];
    }
};
struct Status {
    Browser browser;
    audio_out::Input source = audio_out::Input::LineIn;
    bool source_error       = false;
    deck::Page page         = deck::Count;
    bool active = false, recording = false, confirm = false;
    int volume = 28, gain = 6, view = 0, frequency = 5, station = 0;
    uint32_t elapsed = 0, duration = 0, rate = deck_config::capture_rate_hz;
    char name[26] = {}, message[42] = {};
    int16_t signal[256] = {};
    int peaks[2]        = {};
};
// Consume the RTC page token once, before starting the audio workers.
deck::Page boot_page();
void start();
bool resuming();
// The UI sends commands to the worker and reads a copy of its latest snapshot.
// The worker owns the capture stream, decoder and open files.
void select(deck::Page page);
void key(int index, bool held);
void adjust_volume(deck::Page page, int index);
void choose(audio_out::Input source);
Status status();
}  // namespace local
