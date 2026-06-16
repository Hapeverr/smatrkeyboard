/**
 * @file    pose_device.h
 * @brief   MPU6050 姿态传感器驱动 —— 公开 API
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 你能用这个驱动做什么？
 * ============================================================================
 *
 * 两个公开函数：
 *
 *   1. pose_init()        — 唤醒 MPU6050 + 配置量程（scheduler 自动调，你不管）
 *   2. pose_read_all()    — 读一次 6 轴原始数据（加速度 + 陀螺仪）
 *
 * 一个公开结构体：
 *
 *   pose_raw_data_t       — 6 轴原始值（int16_t，未换算为物理单位）
 *
 * 使用示例（在你自己写的任务里）：
 *
 *   pose_raw_data_t raw;
 *   if (pose_read_all(&raw) == ESP_OK) {
 *       // raw.accel_x / accel_y / accel_z  → 加速度原始 ADC 值
 *       // raw.gyro_x  / gyro_y  / gyro_z   → 陀螺仪原始 ADC 值
 *   }
 *
 * 如果你想要已经算好的角度（pitch/roll/yaw），不要直接调本驱动，
 * 而是从 FreeRTOS 队列 ctx->qhPoseDisplay 里 xQueueReceive 拿 pose_data_t。
 *
 * ============================================================================
 * 分层约束
 * ============================================================================
 *
 * 本组件属于 device 层（硬件抽象），只负责和 MPU6050 芯片对话：
 *   - 不调 FreeRTOS 队列 API
 *   - 不写 while(1) 任务循环
 *   - 不知道"姿态数据要发给谁"
 *
 * 任务循环和队列操作都在 app 层（pose_app.c）里。
 */

#ifndef SMARTKB_POSE_DEVICE_H
#define SMARTKB_POSE_DEVICE_H

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief MPU6050 6 轴原始传感器读数
 *
 * 一次 pose_read_all() 调用填满整个结构体。
 * 数值是 MPU6050 内部 ADC 的原始输出（有符号 16 位整数），
 * 不是物理单位（g 或 °/s）。
 *
 * 量程由 pose_init() 配置：
 *   - 加速度计 ±2g   → 满量程对应 ±16384
 *   - 陀螺仪   ±250°/s → 满量程对应 ±131
 *
 * 温度寄存器也在这个连续数据块里（地址 0x41-0x42），
 * 但本结构体不包含温度字段（读出来跳过即可）。
 */
typedef struct {
    int16_t accel_x;   /**< 加速度 X 轴（raw ADC） */
    int16_t accel_y;   /**< 加速度 Y 轴（raw ADC） */
    int16_t accel_z;   /**< 加速度 Z 轴（raw ADC） */
    int16_t gyro_x;    /**< 陀螺仪 X 轴（raw ADC） */
    int16_t gyro_y;    /**< 陀螺仪 Y 轴（raw ADC） */
    int16_t gyro_z;    /**< 陀螺仪 Z 轴（raw ADC） */
} pose_raw_data_t;

/**
 * @brief  初始化 MPU6050 传感器
 *
 * 做三件事：
 *   1. 从共享 I2C0 总线拿句柄，注册 MPU6050 设备（地址 0x68）
 *   2. 写 PWR_MGMT_1 = 0x00  唤醒芯片（MPU6050 上电默认睡眠！）
 *   3. 配置量程：加速度 ±2g，陀螺仪 ±250°/s
 *
 * @note   如果 I2C0 总线还没初始化，直接报错 ESP_ERR_INVALID_STATE
 * @note   由 scheduler 在 vSchedInit() 阶段自动调用，用户代码不应手动调
 * @note   重复调用是安全的（除注册设备外，其余为幂等写寄存器）
 */
void pose_init(void);

/**
 * @brief  读取 MPU6050 全部 6 轴原始传感器数据
 *
 * 从 ACCEL_XOUT_H（寄存器地址 0x3B）开始连续读 14 字节，
 * 一次 I2C 事务拿到所有加速度和陀螺仪数据。
 *
 * @param[out]  raw  接收原始数据的结构体指针（调用者分配内存）
 * @return      ESP_OK                  读取成功
 * @return      ESP_ERR_INVALID_ARG     raw 是 NULL
 * @return      ESP_ERR_INVALID_STATE   pose_init() 还没调过（设备句柄为空）
 * @return      其他                     I2C 通信失败（硬件问题）
 *
 * @note   温度数据（buf[6-7]）被读取但跳过不解析，因为连续读 14 字节
 *         比跳过中间 2 字节再发一次命令更快。
 */
esp_err_t pose_read_all(pose_raw_data_t *raw);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_POSE_DEVICE_H */
