#include "stats_app.h"
#include "cdc_device.h"
#include "keymap.h"

#include <stdio.h>
#include <string.h>

static const char *TAG = "stats";

#define STATS_PERSIST_EVERY_PRESSES 20U
#define STATS_IDLE_DELAY_MS         100U

static void stats_send_heatmap_key(const char *key_name)
{
    if (key_name == NULL || key_name[0] == '\0' ||
        strcmp(key_name, "--") == 0) {
        return;
    }

    char line[32];
    int len = snprintf(line, sizeof(line), "STATE:KEY:%s\n", key_name);
    if (len <= 0 || len >= (int)sizeof(line)) {
        return;
    }

    cdc_write_string(line);
}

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

        const char *key_name = smartkb_key_name(keymap_get(event.row, event.col));
        stats_record_key_press(key_name, xTaskGetTickCount() * portTICK_PERIOD_MS);
        stats_send_heatmap_key(key_name);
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
