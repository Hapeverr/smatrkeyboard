#include "keyboard_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "keyboard";

void task_keyboard(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: scan matrix, debounce, post keyboard_event_t to queues
         * ctx->qhKeyboardStats, ctx->qhKeyboardHid, ctx->qhKeyboardDisplay */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
