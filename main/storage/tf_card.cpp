#include "storage/paths.h"
#include "board/hardware.h"
#include "media/pipeline.h"
#include "driver/sdspi_host.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <cstring>

namespace media {
namespace {
sdmmc_card_t *card;
int64_t next_probe;
}  // namespace

bool mounted()
{
    return card != nullptr;
}

// Called only by the current FATFS owner, never by the display task.
static bool check_card()
{
    if (!card) return false;
    if (sdmmc_get_status(card) == ESP_OK) return true;
    vTaskDelay(pdMS_TO_TICKS(12));
    if (sdmmc_get_status(card) == ESP_OK) return true;
    if (file) close();
    release_record_buffer();
    auto result = esp_vfs_fat_sdcard_unmount(DECK_TF_ROOT, card);
    card        = nullptr;
    reset_browser();
    ESP_LOGW("media", "TF removed, unmount %s", esp_err_to_name(result));
    return false;
}

bool mount()
{
    if (check_card()) return true;
    next_probe = esp_timer_get_time() + 1500000;
    // M5GFX already owns SPI3 and arbitrates transfers via spi_device_acquire_bus.
    sdmmc_host_t host            = SDSPI_HOST_DEFAULT();
    host.slot                    = board::hardware::tf_host;
    sdspi_device_config_t device = SDSPI_DEVICE_CONFIG_DEFAULT();
    device.host_id               = board::hardware::tf_host;
    device.gpio_cs               = board::hardware::tf_cs;
    esp_vfs_fat_sdmmc_mount_config_t cfg{};
    cfg.max_files              = 3;
    cfg.format_if_mount_failed = false;
    const auto start           = esp_timer_get_time();
    auto result                = esp_vfs_fat_sdspi_mount(DECK_TF_ROOT, &host, &device, &cfg, &card);
    ESP_LOGI("media", "TF mount %s in %u ms", esp_err_to_name(result), unsigned((esp_timer_get_time() - start) / 1000));
    if (result != ESP_OK) card = nullptr;
    return card != nullptr;
}

bool poll_card(local::Status &s)
{
    if (s.page != deck::Player && s.page != deck::Recorder && s.page != deck::Radio) return false;
    const auto now = esp_timer_get_time();
    if (now < next_probe) return false;
    next_probe = now + 600000;
    if (card) {
        if (check_card()) return false;
        if (s.page == deck::Radio && s.active) return false;
        s.active = s.recording = s.confirm = false;
        s.browser                          = local::Browser{};
        s.name[0]                          = 0;
        s.elapsed = s.duration = 0;
        strlcpy(s.message, "Insert FAT32 TF card", sizeof(s.message));
    } else {
        if (s.page == deck::Radio && s.active) return false;
        if (!mount()) return false;
        if (s.page == deck::Player)
            browse(s);
        else
            strlcpy(s.message, s.page == deck::Recorder ? "48 kHz / WAV" : "TF: RADIO.TXT  /  B to start",
                    sizeof(s.message));
    }
    return true;
}
}  // namespace media
