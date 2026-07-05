/**
 * @file    ai_client.h
 * @brief   AI 翻译 client device 层 — 纯 HTTP + JSON 操作
 * @author  hapever
 * @date    2026-06-25
 *
 * device 层约定：不调 FreeRTOS API（不调 xTaskCreate / vTaskDelay / xQueueSend）。
 * 只做 HTTP POST、JSON 解析、NVS 读取等无 OS 依赖的操作。
 *
 * 调用方（ai_app）负责 WiFi 状态检查和错误码 → OLED / CDC 的映射。
 */

#ifndef SMARTKB_AI_CLIENT_DEVICE_H
#define SMARTKB_AI_CLIENT_DEVICE_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================
 * 错误码（负值）
 * ======================================================================== */

#define AI_ERR_WIFI_OFFLINE     -1   /**< WiFi 未连接                     */
#define AI_ERR_NETWORK          -2   /**< DNS 解析失败 / 连接超时（重试后）      */
#define AI_ERR_UNAUTHORIZED     -3   /**< HTTP 401 — API Key 无效（不重试）    */
#define AI_ERR_RATE_LIMITED     -4   /**< HTTP 429 — 限频（重试后仍失败）         */
#define AI_ERR_SERVER           -5   /**< HTTP 500 — 服务端错误（重试后仍失败）    */
#define AI_ERR_NVS_NOT_CONFIG   -6   /**< NVS 中无 api_key 或 api_endpoint  */
#define AI_ERR_PARSE            -7   /**< 响应 JSON 解析失败               */
#define AI_ERR_REQUEST_FAILED   -8   /**< HTTP 请求发送/接收异常              */

/* ========================================================================
 * 公开 API
 * ======================================================================== */

/**
 * @brief 调用云端大模型翻译文本
 *
 * 从 NVS 读取 api_key 和 api_endpoint（由 cfg_app 写入），
 * 构造 OpenAI 兼容的 chat/completions 请求发给 DeepSeek API。
 *
 * 错误处理策略（内建重试）：
 *   WiFi 离线        → 立即返回 AI_ERR_WIFI_OFFLINE
 *   DNS / 超时       → 重试 1 次，仍失败返回 AI_ERR_NETWORK
 *   HTTP 401         → 立即返回 AI_ERR_UNAUTHORIZED，不重试
 *   HTTP 429         → 等待 3 秒后重试 1 次，仍失败返回 AI_ERR_RATE_LIMITED
 *   HTTP 500         → 重试 1 次，仍失败返回 AI_ERR_SERVER
 *
 * @param text            待翻译文本（null-terminated UTF-8）
 * @param from_lang       源语言（"zh"/"en"/"auto" 等）
 * @param to_lang         目标语言（"zh"/"en"/...）
 * @param[out] result     结果缓冲区（由调用方分配）
 * @param result_max_len  结果缓冲区最大容量（含 '\0'）
 * @return 0 成功，负数 = 错误码（见上方 AI_ERR_* 定义）
 */
int ai_translate(const char *text, const char *from_lang, const char *to_lang,
                 char *result, int result_max_len);

/**
 * @brief Run a board-side AI action on selected clipboard text.
 *
 * The ESP32 owns prompt construction and cloud invocation. The PC App only
 * supplies clipboard text and receives the result back over CDC.
 *
 * @param text            selected clipboard text, null-terminated UTF-8
 * @param action          AI action to run
 * @param from_lang       source language for translate, may be NULL otherwise
 * @param to_lang         target language for translate, may be NULL otherwise
 * @param[out] result     result buffer allocated by caller
 * @param result_max_len  result buffer capacity including '\0'
 * @return 0 on success, negative AI_ERR_* on failure
 */
int ai_run_action(const char *text, ai_action_t action,
                  const char *from_lang, const char *to_lang,
                  char *result, int result_max_len);

void chat_history_clear(void);

/**
 * @brief 检测输入文本的主要语言
 *
 * 统计中文字符（Unicode CJK 范围 0x4E00–0x9FFF / 0x3400–0x4DBF）占比：
 *   - 中文字符 ≥ 40% → "zh"
 *   - 中文字符 ≤ 10% → "en"
 *   - 混合             → "auto"
 *
 * @param text null-terminated UTF-8 文本
 * @return "zh" / "en" / "auto"（只读字符串，不要 free）
 */
const char *detect_language(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_AI_CLIENT_DEVICE_H */
