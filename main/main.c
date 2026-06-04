/**
 * @file    main.c
 * @brief   SmartKB 固件入口 — 框架初始化 + 启动调度器
 * @author  hapever
 * @date    2026-05-30
 */

#include <stdio.h>
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"

#include "scheduler.h"
#include "task_table.h"

static const char *TAG = "smartkb";

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    vSchedInit(taskTable, TASK_COUNT, queueTable, QUEUE_COUNT);
    vSchedStart();

    ESP_LOGI(TAG, "SmartKB firmware booted. %d tasks running.", TASK_COUNT);
}
