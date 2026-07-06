#include "display_app.h"
#include "keymap.h"
#include "translate_app.h"
#include "oled_ui.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "display";

#define DISPLAY_REFRESH_MS 200U

/* 阶段1：1=屏幕交给 astra（画测试帧验证桥），0=保留原字符显示逻辑 */
#define DISPLAY_USE_ASTRA 1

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

static void drain_pose_queue(QueueHandle_t queue, pose_data_t *pose, bool *valid)
{
    if (queue == NULL || pose == NULL || valid == NULL) {
        return;
    }

    while (xQueueReceive(queue, pose, 0) == pdPASS) {
        *valid = true;
    }
}

void task_display(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

#if DISPLAY_USE_ASTRA
    /* 阶段1：astra 桥验证 —— 初始化 u8g2/HAL 后循环画测试帧刷屏。
       DISPLAY_USE_ASTRA 设为 0 可一键切回下方原字符显示逻辑。 */
    oled_ui_init(ctx);
    while (1) {
        oled_ui_tick();
        vTaskDelay(pdMS_TO_TICKS(10));   /* 400kHz 下满屏刷新约 23ms，动画流畅 */
    }
#else
    display_msg_t wifi_msg = {0};
    bool wifi_valid = false;
    const char *last_key = "--";
    stats_snapshot_t stats = {0};
    pose_data_t pose = {0};
    bool pose_valid = false;
    char translate_status[9] = {0};
    char last_translate_status[9] = {0};

    display_write_line(0, "");
    display_write_line(9, "SmartKB");
    display_write_line(8, "WiFi:--");
    display_write_line(7, "Key:--");
    display_write_line(6, "WPM:000");
    display_write_line(5, "CNT:0000");

    while (1) {
        drain_wifi_queue(ctx->qhWifiDisplay, &wifi_msg, &wifi_valid);
        drain_keyboard_queue(ctx->qhKeyboardDisplay, &last_key);
        drain_pose_queue(ctx->qhPoseDisplay, &pose, &pose_valid);
        stats_get_snapshot(&stats);

        if (stats.has_key) {
            last_key = stats.last_key;
        }

        if (wifi_valid) {
            display_write_line(8, "%s", wifi_msg.text);
        }

        if (translate_get_status(translate_status, sizeof(translate_status))) {
            if (strcmp(translate_status, last_translate_status) != 0) {
                display_write_line(0, "%s", translate_status);
                snprintf(last_translate_status, sizeof(last_translate_status),
                         "%s", translate_status);
            }
        } else if (last_translate_status[0] != '\0') {
            display_write_line(0, "");
            last_translate_status[0] = '\0';
        }

        display_write_line(9, "SmartKB");
        display_write_line(7, "Key:%s", last_key);
        display_write_line(6, "WPM:%03u", (unsigned)display_wpm(stats.wpm));
        if (pose_valid && pose.tilt > POSE_WARNING_DEG) {
            display_write_line(5, "POSE!");
        } else {
            display_write_line(5, "CNT:%04lu",
                               (unsigned long)(stats.session_presses % 10000U));
        }

        vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS));
    }
#endif
}
