#include "hid_app.h"
#include "keymap.h"

static const char *TAG = "hid";

static bool pressed_matrix[ROW_NUM][COL_NUM];

static void build_hid_report(uint8_t *modifier, uint8_t keycode[6])
{
    *modifier = 0;
    memset(keycode, 0, 6);

    uint8_t key_count = 0;

    for (uint8_t row = 0; row < ROW_NUM; row++) {
        for (uint8_t col = 0; col < COL_NUM; col++) {
            if (!pressed_matrix[row][col]) {
                continue;
            }

            smartkb_key_t key = keymap_get(row, col);
            *modifier |= key.modifier;

            if (key.keycode == KC_NO || key.keycode == KC_FN) {
                continue;
            }

            if (key_count < 6) {
                keycode[key_count] = key.keycode;
                key_count++;
            }
        }
    }
}

void task_hid(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    keyboard_event_t event;
    uint8_t modifier;
    uint8_t keycode[6];

    while (1) {
        if (ctx->qhKeyboardHid == NULL) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        if (xQueueReceive(ctx->qhKeyboardHid, &event, pdMS_TO_TICKS(10)) != pdTRUE) {
            continue;
        }

        if (event.row >= ROW_NUM || event.col >= COL_NUM) {
            ESP_LOGW(TAG, "drop invalid key event row=%u col=%u",
                     event.row, event.col);
            continue;
        }

        pressed_matrix[event.row][event.col] = event.pressed;

        build_hid_report(&modifier, keycode);
        hid_keyboard_report(modifier, keycode);
    }
}
