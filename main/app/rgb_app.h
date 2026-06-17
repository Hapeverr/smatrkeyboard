#ifndef SMARTKB_RGB_APP_H
#define SMARTKB_RGB_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief RGB LED 后台任务
 *
 * 每 25ms 一个 tick：
 * - 检查 qhRgbCommand 队列是否有新命令，有就启动对应效果
 * - 推动当前效果动画（闪烁翻灯、呼吸渐变）
 * - 效果到期（duration_ms）自动关灯
 *
 * 支持的动画由 rgb_effect_t 枚举定义：
 *   OFF=关  SOLID=常亮  BLINK=闪烁  BREATH=呼吸
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_rgb(void *pvParameters);

/**
 * @brief 向 RGB 命令队列发送命令
 *
 * 任何 task 都可以调这个函数来控制 LED 灯光。
 * 队列是多对一：多生产者 → task_rgb 单一消费者。
 *
 * @param qhRgbCommand 队列句柄，取 ctx->qhRgbCommand
 * @param cmd          命令指针（效果/颜色/亮度/周期/时长）
 * @param ticks_to_wait 队列满时等待多久，一般填 0（不阻塞）
 * @return true 发送成功，false 失败（队列满或参数为 NULL）
 *
 * 用法：
 * @code
 *   // 红灯常亮
 *   rgb_command_t cmd = rgb_make_solid(rgb_make_color(255,0,0), 128);
 *   rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
 *
 *   // 蓝灯呼吸 3 秒
 *   rgb_command_t cmd2 = rgb_make_breath(rgb_make_color(0,0,255), 200, 1000, 3000);
 *   rgb_send_command(ctx->qhRgbCommand, &cmd2, 0);
 *
 *   // 关灯
 *   rgb_command_t off = rgb_make_off();
 *   rgb_send_command(ctx->qhRgbCommand, &off, 0);
 * @endcode
 */
bool rgb_send_command(QueueHandle_t qhRgbCommand,
                      const rgb_command_t *cmd,
                      TickType_t ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_RGB_APP_H */
