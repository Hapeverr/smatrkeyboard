#include "wifi_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "wifi";

void task_wifi(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: connect to AP, maintain connection, MQTT publish
         * ctx->qhWifiDisplay */
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
