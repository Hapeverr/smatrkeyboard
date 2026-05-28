#include "stats.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"

static const char *TAG = "stats";

void stats_init(void)
{
    /* Open the smartkb NVS partition (nvs_flash_init already called in app_main). */
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_PARTITION_NAME, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        nvs_close(nvs_handle);
    }
    ESP_LOGI(TAG, "initialized (NVS partition: \"%s\")", NVS_PARTITION_NAME);
}

void task_stats(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, compute WPM, persist to NVS */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
