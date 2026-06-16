/**
 * @file    pose_device.h
 * @brief   SmartKB 姿态传感器设备驱动 —— 头文件（公开 API）
 * @author  hapever
 * @date    2026-06-16
 *
 * 目前只暴露一个 pose_init()，功能仅限于 I2C 总线上的设备探测。
 * 完整驱动待后续实现。
 */

#ifndef SMARTKB_POSE_DEVICE_H
#define SMARTKB_POSE_DEVICE_H

#include "config.h"              /* MPU6050_I2C_ADDR, I2C0_TIMEOUT_MS */
#include "driver/i2c_master.h"   /* i2c_master_bus_handle_t 类型 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  初始化 MPU6050（当前仅 I2C 设备探测）
 *
 * 从共享 I2C0 总线拿句柄，探测地址 0x68 是否有设备应答。
 * 前置条件：i2c_bus_init() 已由调度器先调用。
 */
void pose_init(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_POSE_DEVICE_H */
