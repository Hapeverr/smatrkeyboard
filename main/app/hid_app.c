#include "hid_app.h"
#include "esp_log.h"

static const char *TAG = "hid";

void task_hid(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, build HID report, transmit */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
