#include "stats_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "stats";

void task_stats(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, compute WPM, persist to NVS
         * ctx->qhKeyboardStats */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
