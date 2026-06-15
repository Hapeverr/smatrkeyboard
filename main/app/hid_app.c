#include "hid_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "hid";

void task_hid(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, build HID report, transmit
         * ctx->qhKeyboardHid */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
