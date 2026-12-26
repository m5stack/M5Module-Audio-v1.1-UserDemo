#include "board/board.h"
#include "board/hardware.h"
#include "deck_config.h"
#include "esp_app_desc.h"
#include "apps/bluetooth/bt_music.h"
#include "ui/deck.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "audio/local_audio.h"
#include "apps/bluetooth/now_playing.h"
#include <lvgl.h>

namespace {
// The audio bus is ready before the splash starts. Let the BT stack initialize
// concurrently, then give menu input to the normal UI loop.
struct BtStartup {
    TaskHandle_t owner;
    bool output_ready;
};

void start_bt(void *context)
{
    const auto request = *static_cast<BtStartup *>(context);
    music::init(request.output_ready);
    xTaskNotifyGive(request.owner);
    vTaskDelete(nullptr);
}
}  // namespace

extern "C" void app_main()
{
    ESP_LOGI("deck", "%s %s", deck_config::device_name, esp_app_get_description()->version);
    if (!board::init_panel()) return;
    // Basic v2.7 feeds its always-enabled NS4150 speaker amp from GPIO25.
    // Audio output in this demo goes through Module Audio (J2), so hold the
    // unused speaker input low instead of leaving it floating.
    ESP_ERROR_CHECK(gpio_set_direction(board::hardware::speaker, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(board::hardware::speaker, 0));

    const auto initial = local::boot_page();
    const bool cold    = initial == deck::Count;
    // Keep Classic memory available even when resuming directly into local audio.
    if (!cold && initial != deck::Bluetooth) music::release_ble();
    if (!board::init_display()) return;
    if (cold) {
        static BtStartup startup;
        startup.owner        = xTaskGetCurrentTaskHandle();
        startup.output_ready = audio_out::init() == ESP_OK;
        deck::init(initial);
        lv_timer_handler();
        if (xTaskCreatePinnedToCore(start_bt, "bt_start", 6144, &startup, 4, nullptr, 0) == pdPASS) {
            while (!ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5))) {
                deck::tick(board::millis_now(), -1, 0);
                lv_timer_handler();
            }
        } else {
            music::init(startup.output_ready);
        }
        deck::boot_ready();
    } else {
        if (initial == deck::Bluetooth)
            music::init(audio_out::init() == ESP_OK);
        else
            local::start();
        deck::init(initial);
    }
    {
        // Use the LVGL pool for the one persistent thumbnail on the BT profile.
        constexpr size_t bytes = now_playing::side * now_playing::side * sizeof(uint16_t);
        auto *cover            = static_cast<uint16_t *>(lv_malloc(bytes));
        if (cold || initial == deck::Bluetooth)
            now_playing::start(cover);
        else
            now_playing::reserve_local(cover);
    }
    board::init_keys();
    auto report = board::millis_now();
    while (true) {
        board::service_display();
        auto now = board::millis_now();
        board::poll_keys(now);
        lv_timer_handler();
        if (now - report >= 3000) {
            music::report();
            board::report_display(now - report);
            report = now;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
