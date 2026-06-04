#include "buzzer_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "buzzer";

void task_buzzer(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: receive tone commands, set LEDC duty for beeps */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
