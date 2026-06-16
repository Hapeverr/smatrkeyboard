#include "display_app.h"

static const char *TAG = "display";

void task_display(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");

    uint32_t tick = 0;
    ESP_ERROR_CHECK(display_printf(0, "SmartKB"));
    ESP_ERROR_CHECK(display_printf(1, "OLED OK"));
    ESP_ERROR_CHECK(display_printf(2, "I2C0 OK"));
    ESP_ERROR_CHECK(display_printf(3, "SSD1309"));

    while (1) {
        /* TODO: dequeue keyboard/pose/wifi events, render to OLED
         * ctx->qhKeyboardDisplay, ctx->qhPoseDisplay, ctx->qhWifiDisplay */
        ESP_ERROR_CHECK(display_printf(4, "CNT:%04lu", (unsigned long)tick++));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
