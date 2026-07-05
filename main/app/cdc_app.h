/**
 * @file    cdc_app.h
 * @brief   CDC 通信 app 层 — 收 CDC 字节流，分行解析，命令路由
 * @author  hapever
 * @date    2026-06-25
 *
 * cdc_app 负责：
 *   1. 从 CDC device 层读字节 → 行缓冲（\n 分行，最大 512 字节）
 *   2. 解析 CMD[:payload] 格式命令
 *   3. 路由到对应队列（RGB → qhRgbCommand, CFG → qhCfgCommand）
 *   4. 处理 CLIP 请求（发送 + 1s 超时 + OLED 离线提示）
 *
 * 不拥有自己的输入队列——直接从 CDC device 层读字节流。
 */

#ifndef SMARTKB_CDC_APP_H
#define SMARTKB_CDC_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief CDC 通信后台任务
 *
 * 每 10ms 一个 tick：
 * - 从 CDC device 层读可用字节，拼到行缓冲区
 * - 遇到 \n 则解析当前行为 CMD[:payload] 格式并路由
 * - 检查 CLIP 超时（1s 无应答 → 发 "PC:离线" 到 OLED）
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_cdc(void *pvParameters);

/**
 * @brief 发送 CLIP 命令到 PC 并启动 1s 超时
 *
 * 由键盘 app（Fn+C）或其他模块调用。
 * 内部写 "CLIP\n" 到 CDC，记录时间戳，设 clip_pending 标志。
 * cdc_app 主循环监控超时和应答。
 *
 * @param ctx 调度器上下文（用于后续 OLED 超时提示）
 */
void cdc_app_send_clip(stSchedCtxTdf *ctx);

/**
 * @brief Request PC clipboard text for a specific board-side AI action.
 *
 * The PC App only returns clipboard text. The selected action is kept in
 * firmware and attached to the ai_request_t when the OK:<text> response
 * arrives.
 *
 * @param ctx scheduler context
 * @param action board-side AI action to run after clipboard response
 */
void cdc_app_send_clip_action(stSchedCtxTdf *ctx, ai_action_t action);

/**
 * @brief Request PC App to paste one configured VibeCoding prompt slot.
 *
 * The PC App owns long UTF-8 prompt text. Firmware only sends a compact
 * command such as "PROMPT:1\n", then the PC App copies and pastes it.
 *
 * @param ctx  scheduler context, reserved for future status feedback
 * @param slot prompt slot number, 1..3
 */
void cdc_app_send_prompt(stSchedCtxTdf *ctx, uint8_t slot);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CDC_APP_H */
