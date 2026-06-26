/**
 * @file    ai_app.h
 * @brief   AI 翻译 app 层 — FreeRTOS 任务，桥接队列 ↔ ai_client
 * @author  hapever
 * @date    2026-06-25
 *
 * task_ai 阻塞等待 qhAiTranslate 队列中的 ai_request_t，
 * 调用 ai_client 的 ai_translate() 发起云端翻译，
 * 结果通过 CDC 回传给 PC App。
 */

#ifndef SMARTKB_AI_APP_H
#define SMARTKB_AI_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief AI 翻译后台任务
 *
 * 循环等待 qhAiTranslate 队列中的 ai_request_t，收到后：
 * - 调用 ai_translate() 发起 HTTP 请求
 * - 成功：通过 cdc_write_string() 将译文发回 PC App
 * - 失败：通过 cdc_write_string() 发送错误码
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_ai(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_AI_APP_H */
