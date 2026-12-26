#pragma once
#include "deck_config.h"
#include <cstdint>

namespace board {
constexpr uint32_t hold_ms = deck_config::hold_ms;
enum class Edge : uint8_t { Down, Up, Hold };
struct KeyEvent {
    uint32_t stamp;
    int8_t index;
    Edge edge;
};

class KeyFilter {
    static constexpr uint32_t debounce_ms = 20;
    int8_t raw = -1, stable = -1;
    uint32_t changed = 0, start = 0;
    bool long_sent = false;

public:
    template <class Send>
    void sample(int8_t key, uint32_t now, Send send)
    {
        if (raw != key) {
            raw     = key;
            changed = now;
        }
        // Measure both ends from the first sample, even when release lands
        // exactly at the threshold. A pending release cannot extend a tap.
        const uint32_t end = raw == stable ? now : changed;
        if (stable >= 0 && !long_sent && end - start >= hold_ms) {
            if (!send(KeyEvent{now, stable, Edge::Hold})) return;
            long_sent = true;
        }
        if (raw == stable || now - changed < debounce_ms) return;
        if (stable >= 0) {
            if (!send(KeyEvent{now, stable, Edge::Up})) return;
            stable = -1;
        }
        if (raw < 0 || !send(KeyEvent{changed, raw, Edge::Down})) return;
        stable    = raw;
        start     = changed;
        long_sent = false;
    }
};
}  // namespace board
