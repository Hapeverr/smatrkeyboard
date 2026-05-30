#include "wifi_app.h"
#include "esp_log.h"

static const char *TAG = "wifi";

void task_wifi(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: connect to AP, maintain connection, MQTT publish */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
