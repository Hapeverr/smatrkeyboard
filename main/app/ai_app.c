/**
 * @file    ai_app.c
 * @brief   AI translation app task.
 *
 * Data flow:
 *   qhAiTranslate -> ai_translate()
 *     -> success: send AI:<translated_text> to the PC App over CDC
 *     -> failure: send AI:err:<error_text> to the PC App over CDC
 */

#include "ai_app.h"
#include "ai_client.h"
#include "cdc_device.h"
#include "translate_app.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static const char *TAG = "ai";
#define AI_RESULT_BUF_SIZE 4096
#define AI_CDC_CHUNK_MAX_BYTES 384

static void cdc_send_ai_err(int err_code);

static const char *ai_action_log_name(ai_action_t action)
{
    switch (action) {
    case AI_ACTION_TRANSLATE:      return "translate";
    case AI_ACTION_EXPLAIN_CODE:   return "explain_code";
    case AI_ACTION_SUMMARIZE_TEXT: return "summarize_text";
    case AI_ACTION_CHAT:           return "chat";
    default:                       return "translate";
    }
}

static const char *ai_err_to_text(int err_code)
{
    switch (err_code) {
    case AI_ERR_WIFI_OFFLINE:   return "WiFi:FL";
    case AI_ERR_NETWORK:        return "net:err";
    case AI_ERR_UNAUTHORIZED:   return "key:err";
    case AI_ERR_RATE_LIMITED:   return "rate:lim";
    case AI_ERR_SERVER:         return "srv:err";
    case AI_ERR_NVS_NOT_CONFIG: return "nvs:err";
    case AI_ERR_PARSE:          return "prs:err";
    case AI_ERR_REQUEST_FAILED: return "req:err";
    default:                    return "unk:err";
    }
}

static size_t utf8_char_len(unsigned char ch)
{
    if ((ch & 0x80U) == 0U) {
        return 1;
    }
    if ((ch & 0xE0U) == 0xC0U) {
        return 2;
    }
    if ((ch & 0xF0U) == 0xE0U) {
        return 3;
    }
    if ((ch & 0xF8U) == 0xF0U) {
        return 4;
    }
    return 1;
}

static bool utf8_char_is_complete(const char *s, size_t char_len)
{
    if (s == NULL || char_len == 0 || s[0] == '\0') {
        return false;
    }
    for (size_t i = 1; i < char_len; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch == '\0' || (ch & 0xC0U) != 0x80U) {
            return false;
        }
    }
    return true;
}

static void cdc_send_ai_ok(const char *result)
{
    if (result == NULL) {
        return;
    }

    cdc_write_string("AI:begin\n");

    char chunk[AI_CDC_CHUNK_MAX_BYTES + 1];
    char line[AI_CDC_CHUNK_MAX_BYTES + 16];
    size_t pos = 0;
    for (size_t i = 0; result[i] != '\0';) {
        unsigned char ch = (unsigned char)result[i];
        if (ch == '\r' || ch == '\n') {
            if (pos + 1 > AI_CDC_CHUNK_MAX_BYTES) {
                chunk[pos] = '\0';
                snprintf(line, sizeof(line), "AI:chunk:%s\n", chunk);
                cdc_write_string(line);
                pos = 0;
            }
            chunk[pos++] = ' ';
            i++;
        } else {
            size_t char_len = utf8_char_len(ch);
            if (!utf8_char_is_complete(&result[i], char_len)) {
                break;
            }
            if (pos + char_len > AI_CDC_CHUNK_MAX_BYTES) {
                chunk[pos] = '\0';
                snprintf(line, sizeof(line), "AI:chunk:%s\n", chunk);
                cdc_write_string(line);
                pos = 0;
                continue;
            }
            for (size_t j = 0; j < char_len; j++) {
                chunk[pos++] = result[i + j];
            }
            i += char_len;
        }

        if (pos >= AI_CDC_CHUNK_MAX_BYTES) {
            chunk[pos] = '\0';
            snprintf(line, sizeof(line), "AI:chunk:%s\n", chunk);
            cdc_write_string(line);
            pos = 0;
        }
    }

    if (pos > 0) {
        chunk[pos] = '\0';
        snprintf(line, sizeof(line), "AI:chunk:%s\n", chunk);
        cdc_write_string(line);
    }

    cdc_write_string("AI:end\n");
}

static void cdc_send_ai_err(int err_code)
{
    char line[32];
    snprintf(line, sizeof(line), "AI:err:%s\n", ai_err_to_text(err_code));
    cdc_write_string(line);
}

static void handle_ai_request(stSchedCtxTdf *ctx, const ai_request_t *req)
{
    if (req == NULL || req->text[0] == '\0') {
        ESP_LOGW(TAG, "empty AI request");
        cdc_write_string("AI:err:empty_text\n");
        translate_on_result(NULL);
        return;
    }

    ai_action_t action = req->action;
    if (action < AI_ACTION_TRANSLATE || action > AI_ACTION_CHAT) {
        action = AI_ACTION_TRANSLATE;
    }

    const char *from_lang = NULL;
    const char *to_lang = NULL;
    if (action == AI_ACTION_TRANSLATE) {
        from_lang = detect_language(req->text);
        to_lang = (from_lang[0] == 'z' && from_lang[1] == 'h')
            ? "en"
            : "zh";
    }

    ESP_LOGI(TAG, "AI request action=%s text=\"%.40s...\"",
             ai_action_log_name(action), req->text);

    char *result = (char *)malloc(AI_RESULT_BUF_SIZE);
    if (result == NULL) {
        ESP_LOGE(TAG, "result buffer allocation failed");
        cdc_send_ai_err(AI_ERR_REQUEST_FAILED);
        translate_on_result(NULL);
        return;
    }

    result[0] = '\0';
    int ret = ai_run_action(req->text, action, from_lang, to_lang,
                            result, AI_RESULT_BUF_SIZE);

    if (ret == 0) {
        ESP_LOGI(TAG, "AI action ok: \"%.40s...\"", result);
        cdc_send_ai_ok(result);
    } else {
        ESP_LOGW(TAG, "AI action failed: err=%d (%s)",
                 ret, ai_err_to_text(ret));
        cdc_send_ai_err(ret);
    }

    translate_on_result(ret == 0 ? result : NULL);
    free(result);
    (void)ctx;
    (void)req->caller;
}

void task_ai(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    ai_request_t req;

    while (1) {
        if (ctx->qhAiTranslate == NULL) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        if (xQueueReceive(ctx->qhAiTranslate, &req, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        handle_ai_request(ctx, &req);
    }
}
