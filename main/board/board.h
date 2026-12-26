#pragma once
#include <cstdint>

namespace board {
bool init_panel();
void init_keys();
void poll_keys(uint32_t now);
uint32_t millis_now();
bool init_display();
void service_display();
void report_display(uint32_t elapsed_ms);

// Audio worker only. The UI services the request between synchronous DMA flushes.
// A successful loan stays valid until the worker returns it with loan_display(false).
void *loan_display(bool enable);
}  // namespace board
