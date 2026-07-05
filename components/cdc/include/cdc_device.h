/**
 * @file    cdc_device.h
 * @brief   SmartKB CDC 串口 device 层 — 纯硬件/USB 操作
 * @author  hapever
 * @date    2026-06-25
 *
 * device 层约定：不调 FreeRTOS API（不调 xTaskCreate / vTaskDelay / xQueueSend）。
 * 只做 TinyUSB CDC 读写和连接状态查询。
 *
 * USB 描述符已配置 CDC 复合设备（接口 #0 通信 + #1 数据），
 * tusb_config.h 中 CFG_TUD_CDC=1，无需额外初始化 CDC 子系统。
 */

#ifndef SMARTKB_CDC_DEVICE_H
#define SMARTKB_CDC_DEVICE_H

#include "config.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化 CDC 设备层状态
 *
 * TinyUSB 栈已在 hid_init() 中通过 tusb_init() 启动，
 * CDC 作为复合设备的一部分随 TinyUSB 一起工作。
 * 本函数只做内部状态清零，不重复调用 tusb_init()。
 */
void cdc_init(void);

/**
 * @brief 从 CDC 接收缓冲区读取字节
 *
 * 非阻塞——如果主机没发数据，返回 0。
 * app 层 task 每 10ms 调用一次，逐个字节收进行缓冲。
 *
 * @param buf     接收缓冲区，由调用方提供
 * @param max_len 缓冲区最大容量（字节）
 * @return 实际读取的字节数（0 表示无数据）
 */
int cdc_read_bytes(uint8_t *buf, int max_len);

/**
 * @brief 通过 CDC 发送字符串（null-terminated）
 *
 * 内部循环调用 tud_cdc_write() + tud_cdc_write_flush()，直到整串写完
 * 或达到短超时。会检查 tud_cdc_connected() 状态——未连接时静默丢弃。
 * 多 task 同时写 CDC 时由 device 层序列化，避免协议行字节交错。
 *
 * @param str null-terminated 字符串（不含换行可，调用方可自行拼接 \n）
 */
void cdc_write_string(const char *str);

/**
 * @brief 查询 CDC 是否已连接（主机 DTR 已置位）
 *
 * @return true  DTR 置位，串口已打开
 * @return false 未连接或 CDC 未枚举
 */
bool cdc_is_connected(void);

/**
 * @brief 通知 device 层：已发送 CLIP 命令，记录时间戳
 *
 * 供 app 层（cdc_app）在发送 CLIP 后调用，用于超时判断。
 * device 层只记录时间戳（毫秒计数器），不做任何 FreeRTOS 操作。
 */
void cdc_notify_clip_sent(void);

/**
 * @brief 获取自上次 CLIP 发送以来经过的毫秒数
 *
 * @return uint32_t  经过的毫秒数（从未发送过 CLIP 时返回值无意义，调用方应先检查 is_connected）
 */
uint32_t cdc_clip_elapsed_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CDC_DEVICE_H */
