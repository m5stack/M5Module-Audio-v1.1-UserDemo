#include "media/pipeline.h"
#include "esp_wifi_default.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <cstring>

namespace media {
namespace {
EventGroupHandle_t network;
constexpr EventBits_t connected_bit    = BIT0;
constexpr EventBits_t disconnected_bit = BIT1;
esp_netif_t *station_netif;
bool netif_ready, own_loop, wifi_ready;
esp_event_handler_instance_t got_ip, disconnected;
void wifi_event(void *, esp_event_base_t base, int32_t id, void *)
{
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupClearBits(network, disconnected_bit);
        xEventGroupSetBits(network, connected_bit);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(network, connected_bit);
        xEventGroupSetBits(network, disconnected_bit);
    }
}

bool start_wifi()
{
    if (nvs_flash_init() != ESP_OK) return false;
    if (!netif_ready && esp_netif_init() != ESP_OK) return false;
    netif_ready = true;  // lwIP is process-wide and cannot be deinitialized.
    auto result = esp_event_loop_create_default();
    own_loop    = result == ESP_OK;
    if (!own_loop && result != ESP_ERR_INVALID_STATE) return false;
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_WIFI_STA();
    station_netif          = esp_netif_new(&cfg);
    if (!station_netif || esp_netif_attach_wifi_station(station_netif) != ESP_OK ||
        esp_wifi_set_default_wifi_sta_handlers() != ESP_OK)
        return false;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.static_rx_buf_num  = 6;
    init.rx_mgmt_buf_num    = 2;
    init.mgmt_sbuf_num      = 8;
    init.dynamic_rx_buf_num = 8;
    init.dynamic_tx_buf_num = 8;
    init.rx_ba_win          = 6;
    if (esp_wifi_init(&init) != ESP_OK) return false;
    wifi_ready = true;
    network    = xEventGroupCreate();
    return network && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK &&
           esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, nullptr, &got_ip) == ESP_OK &&
           esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, wifi_event, nullptr,
                                               &disconnected) == ESP_OK &&
           esp_wifi_start() == ESP_OK && esp_wifi_set_ps(WIFI_PS_NONE) == ESP_OK;
}

}  // namespace

bool connect_wifi(const char *ssid, const char *password)
{
    if (!network && !start_wifi()) return false;
    if (xEventGroupGetBits(network) & connected_bit) return true;
    wifi_config_t cfg{};
    if (!ssid[0] || strlen(ssid) > sizeof(cfg.sta.ssid) || strlen(password) >= sizeof(cfg.sta.password)) return false;
    memcpy(cfg.sta.ssid, ssid, strlen(ssid));
    memcpy(cfg.sta.password, password, strlen(password));
    if (esp_wifi_set_config(WIFI_IF_STA, &cfg) != ESP_OK) return false;
    // A failed association ends the attempt. Retry within the original connection budget.
    constexpr TickType_t budget = pdMS_TO_TICKS(8500);
    const TickType_t start      = xTaskGetTickCount();
    for (int attempt = 0; attempt < 3; ++attempt) {
        const TickType_t elapsed = xTaskGetTickCount() - start;
        if (elapsed >= budget) break;
        xEventGroupClearBits(network, disconnected_bit);
        if (esp_wifi_connect() != ESP_OK) break;
        const auto bits =
            xEventGroupWaitBits(network, connected_bit | disconnected_bit, pdFALSE, pdFALSE, budget - elapsed);
        if (bits & connected_bit) return true;
        if (!(bits & disconnected_bit)) break;
    }
    return false;
}

void leave_radio()
{
    if (wifi_ready) esp_wifi_stop();
    if (got_ip) esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, got_ip);
    if (disconnected) esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, disconnected);
    got_ip = disconnected = nullptr;
    if (station_netif) esp_netif_destroy_default_wifi(station_netif);
    station_netif = nullptr;
    if (wifi_ready) esp_wifi_deinit();
    wifi_ready = false;
    if (network) vEventGroupDelete(network);
    network = nullptr;
    if (own_loop) esp_event_loop_delete_default();
    own_loop = false;
    ESP_LOGI("radio", "released wifi heap=%u max=%u", unsigned(esp_get_free_heap_size()),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
}
}  // namespace media
