/**
 * @file    cdc_app.c
 * @brief   CDC 通信 app 层实现 — 收 CDC 字节流，分行解析，命令路由
 * @author  hapever
 * @date    2026-06-25
 *
 * 协议格式：CMD[:payload]\n（文本行，最大 512 字节）
 *
 * 路由表（按命令前缀）：
 *   RGB:*        → 解析后发送 rgb_command_t 到 qhRgbCommand
 *   CFG:*        → 解析后发送 cfg_command_t 到 qhCfgCommand
 *   OK:/EMPTY/ERR: → 本地暂存（后续 AI 翻译流水线用）
 *   其他未知命令  → 回复 ERR:unknown:CMD
 */

#include "cdc_app.h"
#include "cdc_device.h"
#include "rgb_app.h"
#include "cfg_app.h"
#include "esp_system.h"

static const char *TAG = "cdc";

#define CDC_LINE_BUF_SIZE    512    /* 单行命令最大字节              */
#define CDC_TASK_TICK_MS     10     /* 轮询 CDC 的间隔（毫秒）       */
#define CLIP_TIMEOUT_MS      1000   /* CLIP 超时（毫秒）             */

static volatile bool s_clip_pending;

static void cdc_publish_display(QueueHandle_t qhWifiDisplay,
                                const char *status_text)
{
    if (qhWifiDisplay == NULL || status_text == NULL) {
        return;
    }
    display_msg_t msg = {0};
    snprintf(msg.text, sizeof(msg.text), "%s", status_text);
    (void)xQueueSend(qhWifiDisplay, &msg, 0);
}

/**
 * @brief 处理 CLIP 响应行（OK:/EMPTY/ERR:），路由到对应队列和 OLED
 * @return true 表示该行已被处理，命令路由层应跳过
 */
static bool process_clip_response(stSchedCtxTdf *ctx, const char *line)
{
    if (strncmp(line, "OK:", 3) == 0) {
        const char *text = line + 3;
        ESP_LOGI(TAG, "CLIP OK: \"%.40s...\"", text);

        ai_request_t req = {0};
        strncpy(req.text, text, sizeof(req.text) - 1);
        req.caller = NULL;
        if (ctx->qhAiTranslate != NULL) {
            (void)xQueueSend(ctx->qhAiTranslate, &req, 0);
        }
        cdc_publish_display(ctx->qhWifiDisplay, "Wait...");
        return true;
    }

    if (strcmp(line, "EMPTY") == 0) {
        ESP_LOGI(TAG, "CLIP EMPTY");
        cdc_publish_display(ctx->qhWifiDisplay, "CB:empt");
        return true;
    }

    if (strncmp(line, "ERR:", 4) == 0) {
        ESP_LOGW(TAG, "CLIP ERR: %s", line + 4);
        cdc_publish_display(ctx->qhWifiDisplay, "CB:err");
        return true;
    }

    return false;
}

static void route_rgb_command(stSchedCtxTdf *ctx, const char *payload)
{
    if (payload == NULL || ctx == NULL) {
        return;
    }

    rgb_command_t cmd = rgb_make_off();

    /* RGB:255,128,0 → 颜色值 */
    if (payload[0] >= '0' && payload[0] <= '9') {
        int r = 0, g = 0, b = 0;
        if (sscanf(payload, "%d,%d,%d", &r, &g, &b) == 3) {
            cmd = rgb_make_solid(rgb_make_color(
                (uint8_t)(r > 255 ? 255 : (r < 0 ? 0 : r)),
                (uint8_t)(g > 255 ? 255 : (g < 0 ? 0 : g)),
                (uint8_t)(b > 255 ? 255 : (b < 0 ? 0 : b))),
                RGB_DEFAULT_BRIGHTNESS);
        }
    }
    /* RGB:effect:xxx → 效果切换 */
    else if (strncmp(payload, "effect:", 7) == 0) {
        const char *effect_str = payload + 7;
        rgb_effect_t effect = RGB_EFFECT_OFF;
        if (strcmp(effect_str, "solid") == 0) {
            effect = RGB_EFFECT_SOLID;
        } else if (strcmp(effect_str, "breath") == 0) {
            effect = RGB_EFFECT_BREATH;
        } else if (strcmp(effect_str, "blink") == 0) {
            effect = RGB_EFFECT_BLINK;
        } else if (strcmp(effect_str, "off") == 0) {
            effect = RGB_EFFECT_OFF;
        } else {
            ESP_LOGW(TAG, "unknown RGB effect: %s", effect_str);
            return;
        }
        cmd = rgb_make_off();
        cmd.effect = effect;
        cmd.brightness = RGB_DEFAULT_BRIGHTNESS;
        cmd.period_ms = RGB_DEFAULT_EFFECT_PERIOD_MS;
    }
    /* RGB:bright:0~10 → 亮度调节 */
    else if (strncmp(payload, "bright:", 7) == 0) {
        int bright_raw = atoi(payload + 7);
        if (bright_raw < 0) bright_raw = 0;
        if (bright_raw > 10) bright_raw = 10;
        cmd = rgb_make_off();
        cmd.effect = RGB_EFFECT_SOLID;
        cmd.brightness = (uint8_t)(((uint32_t)bright_raw * 255U) / 10U);
    }
    else {
        ESP_LOGW(TAG, "unparseable RGB payload: %s", payload);
        return;
    }

    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

static void route_cfg_command(stSchedCtxTdf *ctx, const char *payload)
{
    if (payload == NULL || ctx == NULL) {
        return;
    }

    cfg_command_t cfg_cmd = {0};

    /* CFG:key:sk-xxx → NVS key = "api_key" */
    if (strncmp(payload, "key:", 4) == 0) {
        const char *value = payload + 4;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "api_key", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    }
    /* CFG:endpoint:https://... → NVS key = "api_endpoint" */
    else if (strncmp(payload, "endpoint:", 9) == 0) {
        const char *value = payload + 9;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "api_endpoint", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    }
    /* CFG:wifi:ssid:xxx → NVS key = "wifi_ssid" */
    else if (strncmp(payload, "wifi:ssid:", 10) == 0) {
        const char *value = payload + 10;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "wifi_ssid", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    }
    /* CFG:wifi:pwd:xxx → NVS key = "wifi_password" */
    else if (strncmp(payload, "wifi:pwd:", 9) == 0) {
        const char *value = payload + 9;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "wifi_password", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    }
    else {
        cdc_write_string("CFG:err:unknown_field\n");
        ESP_LOGW(TAG, "unknown CFG field: %s", payload);
        return;
    }

    if (xQueueSend(ctx->qhCfgCommand, &cfg_cmd, 0) != pdPASS) {
        ESP_LOGW(TAG, "CFG queue full, dropping command");
    }
}

void cdc_app_send_clip(stSchedCtxTdf *ctx)
{
    (void)ctx;
    cdc_notify_clip_sent();
    s_clip_pending = true;
    cdc_write_string("CLIP\n");
    ESP_LOGI(TAG, "CLIP sent, waiting for PC response");
}

void cdc_app_send_prompt(stSchedCtxTdf *ctx, uint8_t slot)
{
    (void)ctx;

    if (slot < 1 || slot > 3) {
        ESP_LOGW(TAG, "invalid prompt slot: %u", (unsigned)slot);
        return;
    }

    char cmd[16];
    snprintf(cmd, sizeof(cmd), "PROMPT:%u\n", (unsigned)slot);
    cdc_write_string(cmd);
    ESP_LOGI(TAG, "PROMPT:%u sent", (unsigned)slot);
}

void task_cdc(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    uint8_t line_buf[CDC_LINE_BUF_SIZE];
    int line_pos = 0;

    while (1) {
        /* ── CLIP 超时检查 ── */
        if (s_clip_pending) {
            uint32_t elapsed = cdc_clip_elapsed_ms();
            if (elapsed >= CLIP_TIMEOUT_MS) {
                ESP_LOGW(TAG, "CLIP timeout — PC offline");
                cdc_publish_display(ctx->qhWifiDisplay, "PC:Off");
                s_clip_pending = false;
            }
        }

        /* ── 读 CDC 字节 ── */
        uint8_t byte_buf[64];
        int n = cdc_read_bytes(byte_buf, (int)sizeof(byte_buf));
        if (n <= 0) {
            vTaskDelay(pdMS_TO_TICKS(CDC_TASK_TICK_MS));
            continue;
        }

        /* ── 逐字节写入行缓冲 ── */
        for (int i = 0; i < n; i++) {
            uint8_t ch = byte_buf[i];

            /* 跳过 \r */
            if (ch == '\r') {
                continue;
            }

            /* 遇到 \n → 解析当前行 */
            if (ch == '\n') {
                line_buf[line_pos] = '\0';
                line_pos = 0;

                if (line_buf[0] == '\0') {
                    continue;  /* 空行跳过 */
                }

                const char *line = (const char *)line_buf;
                ESP_LOGI(TAG, "rx: %s", line);

                /* ── CLIP 响应（OK: / EMPTY / ERR:）── */
                if (s_clip_pending &&
                    (strncmp(line, "OK:", 3) == 0 ||
                     strncmp(line, "EMPTY", 5) == 0 ||
                     strncmp(line, "ERR:", 4) == 0)) {
                    s_clip_pending = false;
                    process_clip_response(ctx, line);
                    continue;
                }

                /* ── 命令路由 ── */
                /* CLIP — PC 端可能回传确认（echo），忽略不做处理 */
                if (strcmp(line, "PING") == 0) {
                    cdc_write_string("PONG:SmartKB\n");
                    continue;
                }
                if (strcmp(line, "CLIP") == 0) {
                    continue;
                }
                /* OK: / EMPTY / ERR: — 剪贴板响应（可能非 CLIP 上下文） */
                else if (strncmp(line, "OK:", 3) == 0 ||
                         strcmp(line, "EMPTY") == 0 ||
                         strncmp(line, "ERR:", 4) == 0) {
                    (void)process_clip_response(ctx, line);
                }
                /* RGB: → qhRgbCommand */
                else if (strncmp(line, "RGB:", 4) == 0) {
                    route_rgb_command(ctx, line + 4);
                }
                /* CFG: → qhCfgCommand */
                else if (strncmp(line, "CFG:", 4) == 0) {
                    route_cfg_command(ctx, line + 4);
                }
                /* REBOOT → 软重启 */
                else if (strcmp(line, "REBOOT") == 0) {
                    ESP_LOGW(TAG, "REBOOT command received, restarting...");
                    cdc_write_string("BYE\n");
                    vTaskDelay(pdMS_TO_TICKS(200));
                    esp_restart();
                }
                /* 未知命令 → ERR:unknown:CMD */
                else {
                    /* 截断超长命令名以适应 64 字节响应缓冲 */
                    char err_response[64];
                    char short_cmd[48];
                    strncpy(short_cmd, line, sizeof(short_cmd) - 1);
                    short_cmd[sizeof(short_cmd) - 1] = '\0';
                    snprintf(err_response, sizeof(err_response),
                             "ERR:unknown:%s\n", short_cmd);
                    cdc_write_string(err_response);
                    ESP_LOGW(TAG, "unknown command: %s", line);
                }
            }
            /* 普通字节 → 追加到行缓冲 */
            else {
                if (line_pos < (CDC_LINE_BUF_SIZE - 1)) {
                    line_buf[line_pos++] = ch;
                } else {
                    /* 行溢出，丢弃并重置 */
                    ESP_LOGW(TAG, "line buffer overflow, discarding");
                    line_pos = 0;
                }
            }
        }
    }
}
