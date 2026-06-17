#ifndef SMARTKB_BUZZER_APP_H
#define SMARTKB_BUZZER_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 蜂鸣器后台任务
 *
 * 循环等待 qhBuzzerCommand 队列中的命令，收到后：
 *   buzzer_start(频率, 音量) → 延时 duration_ms → buzzer_stop()
 *
 * 如果一个命令的 freq_hz/duration_ms/duty_percent 任意为 0，
 * 则直接静音跳过。保证启动时蜂鸣器默认不响。
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_buzzer(void *pvParameters);

/**
 * @brief 向蜂鸣器命令队列发送命令
 *
 * 任何 task 都可以调这个函数来让蜂鸣器发声。
 * 队列是多对一：多生产者 → task_buzzer 单一消费者。
 *
 * @param qhBuzzerCommand 队列句柄，取 ctx->qhBuzzerCommand
 * @param cmd             命令指针（蜂鸣频率/时长/音量）
 * @param ticks_to_wait   队列满时等待多久，一般填 0（不阻塞）
 * @return true 发送成功，false 失败（队列满或参数为 NULL）
 *
 * 用法：
 * @code
 *   buzzer_command_t cmd = buzzer_make_beep(500);
 *   buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
 * @endcode
 */
bool buzzer_send_command(QueueHandle_t qhBuzzerCommand,
                         const buzzer_command_t *cmd,
                         TickType_t ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_BUZZER_APP_H */
