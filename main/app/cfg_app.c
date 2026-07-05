/**
 * @file    cfg_app.c
 * @brief   CFG 配置 app 层实现 — 接收 CFG 命令，写入 NVS
 * @author  hapever
 * @date    2026-06-25
 *
 * 处理两类命令：
 *   CFG:key:sk-xxx       → NVS key="api_key"
 *   CFG:endpoint:https:// → NVS key="api_endpoint"
 *
 * 写入后通过 CDC 回复 CFG:ok 或 CFG:err:reason。
 */

#include "cfg_app.h"
#include "cdc_device.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include <string.h>

static const char *TAG = "cfg";
static const uint32_t WIFI_CFG_REBOOT_DELAY_MS = 1000U;

static bool cfg_key_requires_reboot(const char *nvs_key)
{
    return strcmp(nvs_key, "wifi_ssid") == 0 ||
           strcmp(nvs_key, "wifi_password") == 0;
}

bool cfg_send_command(QueueHandle_t qhCfgCommand,
                      const cfg_command_t *cmd,
                      TickType_t ticks_to_wait)
{
    if (qhCfgCommand == NULL || cmd == NULL) {
        return false;
    }

    return xQueueSend(qhCfgCommand, cmd, ticks_to_wait) == pdPASS;
}

static bool cfg_write_nvs_and_reply(const cfg_command_t *cmd)
{
    if (cmd == NULL || cmd->nvs_key[0] == '\0' || cmd->nvs_value[0] == '\0') {
        cdc_write_string("CFG:err:invalid_command\n");
        return false;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open("smartkb", NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        cdc_write_string("CFG:err:nvs_open_failed\n");
        return false;
    }

    err = nvs_set_str(handle, cmd->nvs_key, cmd->nvs_value);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str(%s) failed: %s",
                 cmd->nvs_key, esp_err_to_name(err));
        nvs_close(handle);
        cdc_write_string("CFG:err:nvs_write_failed\n");
        return false;
    }

    err = nvs_commit(handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_commit failed: %s", esp_err_to_name(err));
        nvs_close(handle);
        cdc_write_string("CFG:err:nvs_commit_failed\n");
        return false;
    }

    nvs_close(handle);
    ESP_LOGI(TAG, "CFG saved: %s = %s", cmd->nvs_key, cmd->nvs_value);
    cdc_write_string("CFG:ok\n");

    return cfg_key_requires_reboot(cmd->nvs_key);
}

static void cfg_restart_to_apply_wifi(void)
{
    ESP_LOGW(TAG, "WiFi config changed, restarting to apply");
    vTaskDelay(pdMS_TO_TICKS(50));
    esp_restart();
}

void task_cfg(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    cfg_command_t cmd;
    bool wifi_reboot_pending = false;
    TickType_t wifi_reboot_deadline = 0;

    while (1) {
        if (ctx->qhCfgCommand == NULL) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        TickType_t wait_ticks = portMAX_DELAY;
        if (wifi_reboot_pending) {
            TickType_t now = xTaskGetTickCount();
            TickType_t remaining = wifi_reboot_deadline - now;
            if ((int32_t)remaining <= 0) {
                cfg_restart_to_apply_wifi();
            }
            wait_ticks = remaining;
        }

        if (xQueueReceive(ctx->qhCfgCommand, &cmd, wait_ticks) != pdTRUE) {
            if (wifi_reboot_pending) {
                cfg_restart_to_apply_wifi();
            }
            continue;
        }

        if (cfg_write_nvs_and_reply(&cmd)) {
            wifi_reboot_pending = true;
            wifi_reboot_deadline = xTaskGetTickCount() +
                                   pdMS_TO_TICKS(WIFI_CFG_REBOOT_DELAY_MS);
            ESP_LOGW(TAG, "WiFi config changed, restart scheduled");
        }
    }
}
