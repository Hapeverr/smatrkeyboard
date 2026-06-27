/**
 * @file    translate_app.c
 * @brief   翻译模式 OLED 状态显示 — 纯屏幕层，不碰翻译/AI/CDC 逻辑
 * @author  hapever
 * @date    2026-06-27
 *
 * 职责：翻译过程中在 OLED 行 0 显示状态（Wait / OK / ERR）。
 * 翻译触发和 AI 调用由其他模块（fn_actions / cdc_app / ai_app）负责。
 *
 * 状态流转：
 *   IDLE ──translate_enter()──▶ TRANSLATING (屏幕: "Wait...")
 *     │                              │
 *     │              translate_on_result(ok) → "OK"
 *     │              translate_on_result(NULL)→ "ERR"
 *     │                              │
 *     ◀──────translate_exit()────────┘
 */

#include "translate_app.h"
#include "display_device.h"
#include "esp_log.h"

static const char *TAG = "translate";

typedef enum {
    TM_IDLE = 0,
    TM_TRANSLATING,
} tm_state_t;

static tm_state_t s_state = TM_IDLE;

/* ── 公共 API ──────────────────────────────────────────────────── */

bool translate_is_active(void)
{
    return s_state != TM_IDLE;
}

void translate_enter(void)
{
    s_state = TM_TRANSLATING;
    display_printf(0, "Wait...");
    ESP_LOGI(TAG, "translate mode entered");
}

void translate_exit(void)
{
    s_state = TM_IDLE;
    /* 清理状态行 */
    display_printf(0, " ");
    ESP_LOGI(TAG, "translate mode exited");
}

void translate_on_result(const char *result)
{
    if (s_state != TM_TRANSLATING) {
        return;
    }

    if (result != NULL && result[0] != '\0') {
        display_printf(0, "OK");
    } else {
        display_printf(0, "ERR");
    }

    ESP_LOGI(TAG, "translate result: %s",
             result ? "ok" : "error");
}
