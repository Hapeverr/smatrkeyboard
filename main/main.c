#include <stdio.h>
#include <assert.h>
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"

#include "config.h"

#include "keyboard_device.h"
#include "display_device.h"
#include "pose_device.h"
#include "hid_device.h"
#include "buzzer_device.h"
#include "wifi_device.h"
#include "stats_device.h"

#include "keyboard_app.h"
#include "display_app.h"
#include "pose_app.h"
#include "hid_app.h"
#include "buzzer_app.h"
#include "wifi_app.h"
#include "stats_app.h"

static const char *TAG = "smartkb";

void app_main(void)
{
    /* ---- Framework-level initialisation ------------------------------ */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    /* ---- Create inter-task Queues ----------------------------------- */
    task_context_t ctx = {0};

    ctx.q_keyboard_stats   = xQueueCreate(KEYBOARD_STATS_QUEUE_SIZE,
                                          sizeof(keyboard_event_t));
    ctx.q_keyboard_hid     = xQueueCreate(KEYBOARD_HID_QUEUE_SIZE,
                                          sizeof(keyboard_event_t));
    ctx.q_keyboard_display = xQueueCreate(KEYBOARD_DISPLAY_QUEUE_SIZE,
                                          sizeof(keyboard_event_t));
    ctx.q_pose_display     = xQueueCreate(POSE_DISPLAY_QUEUE_SIZE,
                                          sizeof(pose_data_t));
    ctx.q_wifi_display     = xQueueCreate(WIFI_DISPLAY_QUEUE_SIZE,
                                          sizeof(display_msg_t));

    assert(ctx.q_keyboard_stats   != NULL);
    assert(ctx.q_keyboard_hid     != NULL);
    assert(ctx.q_keyboard_display != NULL);
    assert(ctx.q_pose_display     != NULL);
    assert(ctx.q_wifi_display     != NULL);

    /* ---- Initialise each hardware module ---------------------------- */
    keyboard_init();
    display_init();
    pose_init();
    hid_init();
    buzzer_init();
    wifi_init();
    stats_init();

    /* ---- Spawn FreeRTOS tasks --------------------------------------- */
    xTaskCreate(task_keyboard, "keyboard", KEYBOARD_STACK_SIZE,
                (void *)&ctx, KEYBOARD_PRIORITY, NULL);
    xTaskCreate(task_display,  "display",  DISPLAY_STACK_SIZE,
                (void *)&ctx, DISPLAY_PRIORITY,  NULL);
    xTaskCreate(task_pose,     "pose",     POSE_STACK_SIZE,
                (void *)&ctx, POSE_PRIORITY,     NULL);
    xTaskCreate(task_hid,      "hid",      HID_STACK_SIZE,
                (void *)&ctx, HID_PRIORITY,      NULL);
    xTaskCreate(task_buzzer,   "buzzer",   BUZZER_STACK_SIZE,
                (void *)&ctx, BUZZER_PRIORITY,   NULL);
    xTaskCreate(task_wifi,     "wifi",     WIFI_STACK_SIZE,
                (void *)&ctx, WIFI_PRIORITY,     NULL);
    xTaskCreate(task_stats,    "stats",    STATS_STACK_SIZE,
                (void *)&ctx, STATS_PRIORITY,    NULL);

    ESP_LOGI(TAG, "SmartKB firmware booted. 7 tasks running.");
}
