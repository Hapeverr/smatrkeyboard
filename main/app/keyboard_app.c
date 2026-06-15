#include "keyboard_app.h"

static const char *TAG = "keyboard";

void task_keyboard(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    keyboard_event_t events[16];

    while (1) {
        keyboard_scan();

        uint8_t event_count = keyboard_get_events(events, sizeof(events) / sizeof(events[0]));

        for (uint8_t i = 0; i < event_count; i++) {
            if (ctx->qhKeyboardHid != NULL) {
                (void)xQueueSend(ctx->qhKeyboardHid, &events[i], 0);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(KEYBOARD_SCAN_MS));
    }
}
