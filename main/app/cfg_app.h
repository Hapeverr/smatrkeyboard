/**
 * @file    cfg_app.h
 * @brief   CFG 配置 app 层 — 接收 CFG 命令，写入 NVS
 * @author  hapever
 * @date    2026-06-25
 *
 * cfg_app 作为独立 FreeRTOS task，阻塞等待 qhCfgCommand 队列命令。
 * 收到后写入 NVS 持久化存储，并通过 CDC 回复确认/错误。
 */

#ifndef SMARTKB_CFG_APP_H
#define SMARTKB_CFG_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief CFG 配置后台任务
 *
 * 循环等待 qhCfgCommand 队列中的 cfg_command_t，收到后：
 * - 打开 "smartkb" NVS 分区
 * - 写入键值对
 * - 通过 CDC 回复 "CFG:ok\n" 或 "CFG:err:reason\n"
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_cfg(void *pvParameters);

/**
 * @brief 向 CFG 配置队列发送命令
 *
 * 任何 task 都可以调这个函数来写配置。
 * 队列是多对一：多生产者 → task_cfg 单一消费者。
 *
 * @param qhCfgCommand  队列句柄，取 ctx->qhCfgCommand
 * @param cmd           命令指针（NVS 键 + 值）
 * @param ticks_to_wait 队列满时等待多久，一般填 0（不阻塞）
 * @return true 发送成功，false 失败（队列满或参数为 NULL）
 */
bool cfg_send_command(QueueHandle_t qhCfgCommand,
                      const cfg_command_t *cmd,
                      TickType_t ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CFG_APP_H */
