/**
 * @file    translate_app.c
 * @brief   翻译模式 OLED 状态显示 — 纯屏幕层，不碰翻译/AI/CDC 逻辑
 * @author  hapever
 * @date    2026-06-27
 *
 * 职责：翻译过程中在 OLED 行 0 显示状态（AI:run / AI:ok / AI:err）。
 * 翻译触发和 AI 调用由其他模块（fn_actions / cdc_app / ai_app）负责。
 *
 * 状态流转：
 *   IDLE ──translate_enter()──▶ TRANSLATING (屏幕: "AI:run")
 *     │                              │
 *     │              translate_on_result(ok) → "AI:ok"
 *     │              translate_on_result(NULL)→ "AI:err"
 *     │                              │
 *     ◀──────translate_exit()────────┘
 */

#include "translate_app.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "translate";

typedef enum {
    TM_IDLE = 0,
    TM_TRANSLATING,
} tm_state_t;

static tm_state_t s_state = TM_IDLE;
static char s_status[9] = "";

/* ── 公共 API ──────────────────────────────────────────────────── */

bool translate_is_active(void)
{
    return s_state != TM_IDLE;
}

bool translate_get_status(char *buf, size_t buf_size)
{
    if (buf == NULL || buf_size == 0 || s_status[0] == '\0') {
        return false;
    }

    snprintf(buf, buf_size, "%s", s_status);
    return true;
}

static void translate_set_status(const char *status)
{
    if (status == NULL || status[0] == '\0') {
        s_status[0] = '\0';
        return;
    }

    snprintf(s_status, sizeof(s_status), "%.8s", status);
}

bool translate_enter(void)
{
    if (s_state != TM_IDLE) {
        ESP_LOGI(TAG, "translate busy, trigger ignored");
        return false;
    }

    s_state = TM_TRANSLATING;
    translate_set_status("AI:run");
    ESP_LOGI(TAG, "translate mode entered");
    return true;
}

void translate_exit(void)
{
    s_state = TM_IDLE;
    /* 清理状态行 */
    translate_set_status("");
    ESP_LOGI(TAG, "translate mode exited");
}

void translate_on_result(const char *result)
{
    if (s_state != TM_TRANSLATING) {
        return;
    }

    if (result != NULL && result[0] != '\0') {
        translate_set_status("AI:ok");
    } else {
        translate_set_status("AI:err");
    }
    s_state = TM_IDLE;

    ESP_LOGI(TAG, "translate result: %s",
             result ? "ok" : "error");
}

void translate_on_clip_empty(void)
{
    translate_set_status("CB:emp");
    s_state = TM_IDLE;
}

void translate_on_pc_off(void)
{
    translate_set_status("PC:Off");
    s_state = TM_IDLE;
}

void translate_on_clip_error(void)
{
    translate_set_status("AI:err");
    s_state = TM_IDLE;
}
