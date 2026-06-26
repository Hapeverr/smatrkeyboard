/**
 * @file    translate_app.h
 * @brief   翻译模式 app 层 — 键盘翻译状态机（Fn+T 入口）
 * @author  hapever
 * @date    2026-06-25
 *
 * 状态机：IDLE → CAPTURING → SUBMITTED → IDLE
 *   - IDLE:       正常键盘模式
 *   - CAPTURING:  按键不进 HID，写入本地缓冲区，OLED 实时显示
 *   - SUBMITTED:  已提交给 AI，等待翻译结果
 *
 * 入口：Fn+T（translate_enter，由 hid_app 回调调用）
 * 退出：Esc 取消 / 翻译完成后 translate_on_result
 */

#ifndef SMARTKB_TRANSLATE_APP_H
#define SMARTKB_TRANSLATE_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 查询是否处于翻译模式（CAPTURING 或 SUBMITTED）
 */
bool translate_is_active(void);

/**
 * @brief 进入翻译模式（Fn+T 回调入口）
 *
 * 设置状态为 CAPTURING，初始化缓冲区，发送初始 OLED 提示。
 *
 * @param ctx 调度器上下文
 */
void translate_enter(stSchedCtxTdf *ctx);

/**
 * @brief 强制退出翻译模式（Esc 取消用）
 *
 * 清空缓冲区、恢复状态为 IDLE、OLED 显示 "取消✓"（2 秒）
 *
 * @param ctx 调度器上下文
 */
void translate_exit(stSchedCtxTdf *ctx);

/**
 * @brief 翻译模式下处理单个按键事件
 *
 * 由 keyboard_app 在 event loop 中调用。
 * 只在 translate_is_active() 为 true 时调用。
 *
 * 按键分配：
 *   - 普通键（字母/数字/标点）→ 写入缓冲区
 *   - Backspace               → 删除最后一个字符
 *   - Enter                   → 提交翻译请求到 qhAiTranslate
 *   - Esc                     → 取消并退出
 *   - 修饰键（Ctrl/Shift/Alt/GUI/Fn）→ 忽略
 *
 * @param row     物理行号
 * @param col     物理列号
 * @param pressed true=按下, false=松开（只处理按下事件）
 * @param ctx     调度器上下文
 * @return true   事件已被翻译模式消费（调用方不再投递到 HID/Stats/Display 队列）
 * @return false  事件未被消费（正常情况下不会发生，保留返回值用于扩展）
 */
bool translate_handle_key(uint8_t row, uint8_t col, bool pressed,
                          stSchedCtxTdf *ctx);

/**
 * @brief 翻译结果回调 — ai_app 完成后调用
 *
 * 切换到 IDLE 状态，OLED 显示 "AI ok✓"（3 秒后由 display 任务恢复）。
 *
 * @param ctx    调度器上下文
 * @param result 翻译结果文本（可为 NULL，仅用于日志）
 */
void translate_on_result(stSchedCtxTdf *ctx, const char *result);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_TRANSLATE_APP_H */
