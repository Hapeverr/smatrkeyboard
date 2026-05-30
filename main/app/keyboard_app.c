#include "keyboard_app.h"
#include "esp_log.h"

static const char *TAG = "keyboard";

void task_keyboard(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: scan matrix, debounce, post keyboard_event_t to queues */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
