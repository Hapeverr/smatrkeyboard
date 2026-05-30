#include "display_app.h"
#include "esp_log.h"

static const char *TAG = "display";

void task_display(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard/pose/wifi events, render to OLED */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
