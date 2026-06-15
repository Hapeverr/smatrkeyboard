#include "display_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "display";

void task_display(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard/pose/wifi events, render to OLED
         * ctx->qhKeyboardDisplay, ctx->qhPoseDisplay, ctx->qhWifiDisplay */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
