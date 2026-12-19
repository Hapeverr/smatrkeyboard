/**
 * @file    cdc_app.c
 * @brief   CDC app task: parse serial lines and route commands.
 */

#include "cdc_app.h"
#include "cdc_device.h"
#include "rgb_app.h"
#include "cfg_app.h"
#include "fn_actions.h"
#include "pose_app.h"
#include "translate_app.h"
#include "esp_system.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "cdc";

#define CDC_LINE_BUF_SIZE    512
#define CDC_TASK_TICK_MS     10
#define CLIP_TIMEOUT_MS      3000
#define DEFAULT_AI_ENDPOINT  "https://api.deepseek.com/v1/chat/completions"

static volatile bool s_clip_pending;
static volatile bool s_clip_send_requested;
static ai_action_t s_pending_ai_action = AI_ACTION_TRANSLATE;
static uint8_t s_line_buf[CDC_LINE_BUF_SIZE];
static uint8_t s_byte_buf[64];

static void trim_ascii_whitespace(char *str)
{
    if (str == NULL) {
        return;
    }

    char *start = str;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
        start++;
    }
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }

    size_t len = strlen(str);
    while (len > 0 &&
           (str[len - 1] == ' ' || str[len - 1] == '\t' ||
            str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
}

static void normalize_endpoint_value(char *endpoint, size_t endpoint_len)
{
    if (endpoint == NULL || endpoint_len == 0) {
        return;
    }

    trim_ascii_whitespace(endpoint);

    while (endpoint[0] == ':') {
        memmove(endpoint, endpoint + 1, strlen(endpoint));
    }

    if (strncmp(endpoint, "https://:", 9) == 0) {
        memmove(endpoint + 8, endpoint + 9, strlen(endpoint + 9) + 1);
    } else if (strncmp(endpoint, "http://:", 8) == 0) {
        memmove(endpoint + 7, endpoint + 8, strlen(endpoint + 8) + 1);
    }

    size_t len = strlen(endpoint);
    while (len > 0 && endpoint[len - 1] == '/') {
        endpoint[--len] = '\0';
    }

    bool is_deepseek = strncmp(endpoint, "https://api.deepseek.com", 24) == 0 ||
                       strncmp(endpoint, "http://api.deepseek.com", 23) == 0;
    bool has_chat_path = strstr(endpoint, "/chat/completions") != NULL;
    if (is_deepseek && !has_chat_path) {
        strncpy(endpoint, DEFAULT_AI_ENDPOINT, endpoint_len - 1);
        endpoint[endpoint_len - 1] = '\0';
    }
}

static bool process_clip_response(stSchedCtxTdf *ctx, const char *line)
{
    if (strncmp(line, "OK:", 3) == 0) {
        const char *text = line + 3;

        ai_request_t req = {0};
        req.action = s_pending_ai_action;
        strncpy(req.text, text, sizeof(req.text) - 1);
        req.caller = NULL;
        if (ctx->qhAiTranslate != NULL) {
            if (xQueueSend(ctx->qhAiTranslate, &req, 0) != pdPASS) {
                ESP_LOGW(TAG, "AI translate queue full");
                translate_on_clip_error();
                s_pending_ai_action = AI_ACTION_TRANSLATE;
                return true;
            }
        } else {
            ESP_LOGW(TAG, "AI translate queue unavailable");
            translate_on_clip_error();
            s_pending_ai_action = AI_ACTION_TRANSLATE;
            return true;
        }
        s_pending_ai_action = AI_ACTION_TRANSLATE;
        return true;
    }

    if (strcmp(line, "EMPTY") == 0) {
        ESP_LOGI(TAG, "CLIP EMPTY");
        translate_on_clip_empty();
        s_pending_ai_action = AI_ACTION_TRANSLATE;
        return true;
    }

    if (strncmp(line, "ERR:", 4) == 0) {
        ESP_LOGW(TAG, "Clipboard read failed");
        translate_on_clip_error();
        s_pending_ai_action = AI_ACTION_TRANSLATE;
        return true;
    }

    return false;
}

static void route_rgb_command(stSchedCtxTdf *ctx, const char *payload)
{
    if (payload == NULL || ctx == NULL) {
        return;
    }

    if (payload[0] >= '0' && payload[0] <= '9') {
        int r = 0, g = 0, b = 0;
        if (sscanf(payload, "%d,%d,%d", &r, &g, &b) == 3) {
            fn_actions_rgb_set_color(ctx,
                (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r)),
                (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g)),
                (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b)));
        }
        return;
    }

    if (strncmp(payload, "effect:", 7) == 0) {
        const char *effect_str = payload + 7;
        rgb_effect_t effect;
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
        fn_actions_rgb_set_effect(ctx, effect);
        return;
    }

    if (strncmp(payload, "bright:", 7) == 0) {
        int level = atoi(payload + 7);
        fn_actions_rgb_set_brightness(ctx, (uint8_t)(level < 0 ? 0 : (level > 10 ? 10 : level)));
        return;
    }

    ESP_LOGW(TAG, "unparseable RGB payload: %s", payload);
}

static void route_pose_command(const char *payload)
{
    if (payload == NULL) {
        cdc_write_string("ERR:pose:empty\n");
        return;
    }

    if (strcmp(payload, "on") == 0 || strcmp(payload, "enable") == 0 ||
        strcmp(payload, "1") == 0) {
        pose_app_set_warning_enabled(true);
        cdc_write_string("STATE:POSE:on\n");
        return;
    }

    if (strcmp(payload, "off") == 0 || strcmp(payload, "disable") == 0 ||
        strcmp(payload, "0") == 0) {
        pose_app_set_warning_enabled(false);
        cdc_write_string("STATE:POSE:off\n");
        return;
    }

    if (strcmp(payload, "status") == 0) {
        cdc_write_string(pose_app_is_warning_enabled() ?
                         "STATE:POSE:on\n" :
                         "STATE:POSE:off\n");
        return;
    }

    cdc_write_string("ERR:pose:unknown\n");
    ESP_LOGW(TAG, "unknown POSE payload: %s", payload);
}

static void route_cfg_command(stSchedCtxTdf *ctx, const char *payload)
{
    if (payload == NULL || ctx == NULL) {
        return;
    }

    cfg_command_t cfg_cmd = {0};

    if (strncmp(payload, "key:", 4) == 0) {
        const char *value = payload + 4;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "api_key", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    } else if (strncmp(payload, "endpoint:", 9) == 0) {
        const char *value = payload + 9;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "api_endpoint", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
        if (strncmp(cfg_cmd.nvs_value, "https://", 8) != 0 || cfg_cmd.nvs_value[8] == '\0') {
            cdc_write_string("CFG:err:https_required\n");
            return;
        }
        normalize_endpoint_value(cfg_cmd.nvs_value, sizeof(cfg_cmd.nvs_value));
    } else if (strncmp(payload, "wifi:ssid:", 10) == 0) {
        const char *value = payload + 10;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "wifi_ssid", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    } else if (strncmp(payload, "wifi:pwd:", 9) == 0) {
        const char *value = payload + 9;
        if (value[0] == '\0') {
            cdc_write_string("CFG:err:empty_value\n");
            return;
        }
        strncpy(cfg_cmd.nvs_key, "wifi_password", sizeof(cfg_cmd.nvs_key) - 1);
        strncpy(cfg_cmd.nvs_value, value, sizeof(cfg_cmd.nvs_value) - 1);
    } else {
        cdc_write_string("CFG:err:unknown_field\n");
        ESP_LOGW(TAG, "Unknown CFG field");
        return;
    }

    if (xQueueSend(ctx->qhCfgCommand, &cfg_cmd, 0) != pdPASS) {
        ESP_LOGW(TAG, "CFG queue full, dropping command");
    }
}

void cdc_app_send_clip(stSchedCtxTdf *ctx)
{
    cdc_app_send_clip_action(ctx, AI_ACTION_TRANSLATE);
}

void cdc_app_send_clip_action(stSchedCtxTdf *ctx, ai_action_t action)
{
    (void)ctx;
    if (action < AI_ACTION_TRANSLATE || action > AI_ACTION_CHAT) {
        action = AI_ACTION_TRANSLATE;
    }
    s_pending_ai_action = action;
    s_clip_send_requested = true;
    ESP_LOGI(TAG, "CLIP send requested for AI action %d", (int)action);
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

    int line_pos = 0;

    while (1) {
        if (s_clip_send_requested) {
            s_clip_send_requested = false;
            cdc_notify_clip_sent();
            s_clip_pending = true;
            cdc_write_string("CLIP\n");
            ESP_LOGI(TAG, "CLIP sent, waiting for PC response");
        }

        if (s_clip_pending) {
            uint32_t elapsed = cdc_clip_elapsed_ms();
            if (elapsed >= CLIP_TIMEOUT_MS) {
                ESP_LOGW(TAG, "CLIP timeout, no PC clipboard response");
                translate_on_pc_off();
                s_clip_pending = false;
            }
        }

        int n = cdc_read_bytes(s_byte_buf, (int)sizeof(s_byte_buf));
        if (n <= 0) {
            vTaskDelay(pdMS_TO_TICKS(CDC_TASK_TICK_MS));
            continue;
        }

        for (int i = 0; i < n; i++) {
            uint8_t ch = s_byte_buf[i];

            if (ch == '\r') {
                continue;
            }

            if (ch == '\n') {
                s_line_buf[line_pos] = '\0';
                line_pos = 0;

                if (s_line_buf[0] == '\0') {
                    continue;
                }

                const char *line = (const char *)s_line_buf;
                if (s_clip_pending &&
                    (strncmp(line, "OK:", 3) == 0 ||
                     strncmp(line, "EMPTY", 5) == 0 ||
                     strncmp(line, "ERR:", 4) == 0)) {
                    s_clip_pending = false;
                    process_clip_response(ctx, line);
                    continue;
                }

                if (strcmp(line, "PING") == 0) {
                    cdc_write_string("PONG:SmartKB\n");
                    continue;
                }
                if (strcmp(line, "CLIP") == 0) {
                    continue;
                } else if (strncmp(line, "OK:", 3) == 0 ||
                           strcmp(line, "EMPTY") == 0 ||
                           strncmp(line, "ERR:", 4) == 0) {
                    (void)process_clip_response(ctx, line);
                } else if (strncmp(line, "RGB:", 4) == 0) {
                    route_rgb_command(ctx, line + 4);
                } else if (strncmp(line, "POSE:", 5) == 0) {
                    route_pose_command(line + 5);
                } else if (strncmp(line, "CFG:", 4) == 0) {
                    route_cfg_command(ctx, line + 4);
                } else if (strcmp(line, "REBOOT") == 0) {
                    ESP_LOGW(TAG, "REBOOT command received, restarting...");
                    cdc_write_string("BYE\n");
                    vTaskDelay(pdMS_TO_TICKS(200));
                    esp_restart();
                } else {
                    char err_response[64];
                    char short_cmd[48];
                    strncpy(short_cmd, line, sizeof(short_cmd) - 1);
                    short_cmd[sizeof(short_cmd) - 1] = '\0';
                    snprintf(err_response, sizeof(err_response),
                             "ERR:unknown:%s\n", short_cmd);
                    cdc_write_string(err_response);
                    ESP_LOGW(TAG, "Unknown CDC command");
                }
            } else {
                if (line_pos < (CDC_LINE_BUF_SIZE - 1)) {
                    s_line_buf[line_pos++] = ch;
                } else {
                    ESP_LOGW(TAG, "line buffer overflow, discarding");
                    line_pos = 0;
                }
            }
        }
    }
}
