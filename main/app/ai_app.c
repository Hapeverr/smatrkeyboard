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

#include <stdio.h>
#include <stdlib.h>

static const char *TAG = "ai";
#define AI_RESULT_BUF_SIZE 2048
#define AI_CDC_LINE_BUF_SIZE 512

static void cdc_send_ai_err(int err_code);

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

static void cdc_send_ai_ok(const char *result)
{
    if (result == NULL) {
        return;
    }

    char *line = (char *)malloc(AI_CDC_LINE_BUF_SIZE);
    if (line == NULL) {
        cdc_send_ai_err(AI_ERR_REQUEST_FAILED);
        return;
    }

    size_t pos = 0;
    for (size_t i = 0; result[i] != '\0' && pos < AI_CDC_LINE_BUF_SIZE - 1; i++) {
        char ch = result[i];
        line[pos++] = (ch == '\r' || ch == '\n') ? ' ' : ch;
    }
    line[pos] = '\0';

    cdc_write_string("AI:");
    cdc_write_string(line);
    cdc_write_string("\n");
    free(line);
}

static void cdc_send_ai_err(int err_code)
{
    cdc_write_string("AI:err:");
    cdc_write_string(ai_err_to_text(err_code));
    cdc_write_string("\n");
}

static void handle_translate_request(stSchedCtxTdf *ctx,
                                     const ai_request_t *req)
{
    if (req == NULL || req->text[0] == '\0') {
        ESP_LOGW(TAG, "empty translate request");
        cdc_write_string("AI:err:empty_text\n");
        translate_on_result(NULL);
        return;
    }

    const char *from_lang = detect_language(req->text);
    const char *to_lang = (from_lang[0] == 'z' && from_lang[1] == 'h')
        ? "en"
        : "zh";

    ESP_LOGI(TAG, "translate request: \"%.40s...\" %s->%s",
             req->text, from_lang, to_lang);

    char *result = (char *)malloc(AI_RESULT_BUF_SIZE);
    if (result == NULL) {
        ESP_LOGE(TAG, "result buffer allocation failed");
        cdc_send_ai_err(AI_ERR_REQUEST_FAILED);
        translate_on_result(NULL);
        return;
    }

    result[0] = '\0';
    int ret = ai_translate(req->text, from_lang, to_lang,
                           result, AI_RESULT_BUF_SIZE);

    if (ret == 0) {
        ESP_LOGI(TAG, "translate ok: \"%.40s...\"", result);
        cdc_send_ai_ok(result);
    } else {
        ESP_LOGW(TAG, "translate failed: err=%d (%s)",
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

        handle_translate_request(ctx, &req);
    }
}
