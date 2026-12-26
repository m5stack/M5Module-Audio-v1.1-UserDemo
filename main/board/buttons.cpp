#include "board/hardware.h"
#include "deck_config.h"
#include "board/board.h"
#include "board/key_filter.h"
#include "ui/deck.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace board {
namespace {
using hardware::keys;
StaticQueue_t queue_storage;
constexpr unsigned capacity = 8;
uint8_t events[capacity * sizeof(KeyEvent)];
QueueHandle_t queue;

// The timer task only detects edges. All LVGL and app calls stay on the UI task.
void sample_keys(void *)
{
    static KeyFilter filter;
    const uint32_t now = millis_now();
    int sample         = -1;
    for (int i = 0; i < 3; ++i) {
        if (!gpio_get_level(keys[i])) {
            sample = i;
            break;
        }
    }
    filter.sample(sample, now, [](const KeyEvent &event) { return xQueueSend(queue, &event, 0) == pdTRUE; });
}
}  // namespace

void init_keys()
{
    for (auto pin : keys) ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_INPUT));
    queue = xQueueCreateStatic(capacity, sizeof(KeyEvent), events, &queue_storage);
    esp_timer_create_args_t args{};
    args.callback              = sample_keys;
    args.name                  = "buttons";
    args.skip_unhandled_events = true;
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, deck_config::key_sample_us));
}

void poll_keys(uint32_t now)
{
    static int pressed = -1;
    static uint32_t start;
    KeyEvent event;
    if (xQueueReceive(queue, &event, 0) == pdTRUE) {
        if (event.edge == Edge::Down) {
            pressed = event.index;
            start   = event.stamp;
        } else {
            if (pressed == event.index) deck::key(event.index, event.edge == Edge::Hold);
            pressed = -1;
        }
        now = millis_now();
    }
    deck::tick(now, pressed, pressed < 0 ? 0 : now - start);
}
}  // namespace board
