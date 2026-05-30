#include "stats_app.h"
#include "esp_log.h"

static const char *TAG = "stats";

void task_stats(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, compute WPM, persist to NVS */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
