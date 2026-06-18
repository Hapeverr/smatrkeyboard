#include "stats_app.h"
#include "keymap.h"

static const char *TAG = "stats";

#define STATS_PERSIST_EVERY_PRESSES 20U
#define STATS_IDLE_DELAY_MS         100U

void task_stats(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    keyboard_event_t event;
    uint32_t dirty_presses = 0;

    ESP_LOGI(TAG, "task running");

    while (1) {
        if (ctx->qhKeyboardStats == NULL) {
            vTaskDelay(pdMS_TO_TICKS(STATS_IDLE_DELAY_MS));
            continue;
        }

        if (xQueueReceive(ctx->qhKeyboardStats, &event,
                          pdMS_TO_TICKS(STATS_IDLE_DELAY_MS)) != pdTRUE) {
            continue;
        }

        if (!event.pressed) {
            continue;
        }

        stats_record_key_press(smartkb_key_name(keymap_get(event.row, event.col)),
                               xTaskGetTickCount() * portTICK_PERIOD_MS);
        dirty_presses++;

        if (dirty_presses >= STATS_PERSIST_EVERY_PRESSES) {
            esp_err_t err = stats_persist();
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "persist failed: %s", esp_err_to_name(err));
            }
            dirty_presses = 0;
        }
    }
}
