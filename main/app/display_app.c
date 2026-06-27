#include "display_app.h"
#include "keymap.h"
#include "translate_app.h"
#include <stdarg.h>
#include <stdio.h>

static const char *TAG = "display";

#define DISPLAY_REFRESH_MS 200U
#define POSE_WARNING_DEG   30.0f

static bool pose_is_abnormal(const pose_data_t *pose)
{
    if (pose == NULL) {
        return false;
    }

    return pose->pitch > POSE_WARNING_DEG ||
           pose->pitch < -POSE_WARNING_DEG ||
           pose->roll > POSE_WARNING_DEG ||
           pose->roll < -POSE_WARNING_DEG;
}

static uint16_t display_wpm(uint16_t wpm)
{
    return wpm > 999U ? 999U : wpm;
}

static void display_write_line(uint8_t line, const char *format, ...)
{
    char text[64];
    va_list args;

    va_start(args, format);
    (void)vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    esp_err_t ret = display_print_line(line, text);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "display line %u failed: %s", line, esp_err_to_name(ret));
    }
}

static void drain_pose_queue(QueueHandle_t queue, pose_data_t *pose, bool *valid)
{
    if (queue == NULL || pose == NULL || valid == NULL) {
        return;
    }

    while (xQueueReceive(queue, pose, 0) == pdPASS) {
        *valid = true;
    }
}

static void drain_wifi_queue(QueueHandle_t queue, display_msg_t *msg, bool *valid)
{
    if (queue == NULL || msg == NULL || valid == NULL) {
        return;
    }

    while (xQueueReceive(queue, msg, 0) == pdPASS) {
        *valid = true;
    }
}

static void drain_keyboard_queue(QueueHandle_t queue, const char **last_key)
{
    keyboard_event_t event;

    if (queue == NULL || last_key == NULL) {
        return;
    }

    while (xQueueReceive(queue, &event, 0) == pdPASS) {
        if (event.pressed) {
            *last_key = smartkb_key_name(keymap_get(event.row, event.col));
        }
    }
}

void task_display(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    uint32_t tick = 0;
    pose_data_t pose = {0};
    bool pose_valid = false;
    display_msg_t wifi_msg = {0};
    bool wifi_valid = false;
    const char *last_key = "--";
    stats_snapshot_t stats = {0};

    display_write_line(0, "SmartKB");
    display_write_line(1, "WiFi:--");
    display_write_line(2, "Key:--");
    display_write_line(3, "WPM:000");
    display_write_line(4, "CNT:0000");
    display_write_line(5, "OK");
    display_write_line(6, " ");
    display_write_line(7, " ");

    while (1) {
        drain_pose_queue(ctx->qhPoseDisplay, &pose, &pose_valid);
        drain_wifi_queue(ctx->qhWifiDisplay, &wifi_msg, &wifi_valid);
        drain_keyboard_queue(ctx->qhKeyboardDisplay, &last_key);
        stats_get_snapshot(&stats);

        if (stats.has_key) {
            last_key = stats.last_key;
        }

        if (wifi_valid) {
            display_write_line(1, "%s", wifi_msg.text);
        }

        display_write_line(2, "Key:%s", last_key);
        display_write_line(3, "WPM:%03u", (unsigned)display_wpm(stats.wpm));
        display_write_line(4, "CNT:%04lu",
                           (unsigned long)(stats.session_presses % 10000U));

        /* 翻译模式下 lines 5-7 由 translate_app 接管，display 任务不覆盖 */
        if (!translate_is_active()) {
            if (pose_valid && pose_is_abnormal(&pose)) {
                display_write_line(5, "POSE!");
                display_write_line(6, "P:%5.1f", (double)pose.pitch);
                display_write_line(7, "R:%5.1f", (double)pose.roll);
            } else {
                display_write_line(5, "OK");
                display_write_line(6, " ");
                display_write_line(7, "C:%05lu",
                                   (unsigned long)(tick % 100000U));
            }
        }

        tick++;
        vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS));
    }
}
