/**
 * @file    i2c_bus.h
 * @brief   SmartKB 共享 I2C0 总线 —— 头文件（公开 API）
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 这个组件解决什么问题？
 * ============================================================================
 *
 * OLED（地址 0x3C）和 MPU6050（地址 0x68）都挂在同一根物理 I2C0 总线上：
 *
 *   ESP32-S3 (Master)
 *     GPIO9 (SCL) ──┬── OLED 的 SCL
 *                   └── MPU6050 的 SCL
 *     GPIO8 (SDA) ──┬── OLED 的 SDA
 *                   └── MPU6050 的 SDA
 *
 * 如果 display 和 pose 各自调用 i2c_new_master_bus() 创建 I2C0，
 * 第二个调用会报 ESP_ERR_INVALID_STATE —— 同一个 I2C 端口只能被安装一次。
 *
 * 所以本组件做一件事：创建 I2C0 总线一次，然后 display 和 pose
 * 通过 i2c_bus_get_handle() 拿现成的句柄去通信。
 *
 * ============================================================================
 * I2C 是什么？
 * ============================================================================
 *
 * I2C (Inter-Integrated Circuit) 是一种芯片间通信协议，只需要两根线：
 *
 *   SCL (Serial Clock)       — 时钟线，Master 发出节拍，所有 Slave 跟着走
 *   SDA (Serial Data)        — 数据线，双向传输命令/地址/数据
 *
 * 所有设备并联在这两根线上，靠 7 位设备地址区分"在跟谁说话"：
 *
 *   Master 发 START → 发设备地址+读/写方向 → 对应 Slave 应答 ACK →
 *   发数据 → Master 发 STOP
 *
 * 板上有 4.7kΩ 外部上拉电阻（R5/R6），配合内部弱上拉保证信号稳定。
 *
 * ============================================================================
 * 分层约束
 * ============================================================================
 *
 * 本组件属于 device 层（硬件抽象），不调 FreeRTOS API。
 * 初始化时机由 scheduler 保证：vSchedInit() 先调 i2c_bus_init()，
 * 然后才调 display_init() / pose_init()。
 */

#ifndef SMARTKB_I2C_BUS_H
#define SMARTKB_I2C_BUS_H

#include "driver/i2c_master.h"   /* ESP-IDF I2C 主机驱动：i2c_master_bus_handle_t 等类型 */
#include "esp_err.h"             /* ESP-IDF 统一错误码：ESP_OK / ESP_ERR_* */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  创建 I2C0 共享总线（全项目只调一次）
 *
 * 第一次调用时配置 GPIO9(SCL)/GPIO8(SDA)，创建 I2C0 主机总线，
 * 把句柄存到组件内部的静态变量 s_i2c0_bus 中。
 * 后续重复调用直接返回 ESP_OK（幂等），不会重复创建。
 *
 * 调度器 vSchedInit() 在设备初始化之前调用本函数，
 * 保证 display_init() 和 pose_init() 执行时总线已就绪。
 *
 * @return ESP_OK  总线创建成功（或已存在）
 *         其他     创建失败（GPIO 冲突、时钟配置错误等）
 */
esp_err_t i2c_bus_init(void);

/**
 * @brief  获取 I2C0 共享总线句柄（只读）
 *
 * 返回组件内部保存的总线句柄，外部只能读不能改。
 * display 和 pose 用这个句柄去和各自的设备（OLED / MPU6050）通信。
 *
 * 如果 i2c_bus_init() 还没调过，返回值是 NULL。
 *
 * @return i2c_master_bus_handle_t  总线句柄（可能是 NULL）
 */
i2c_master_bus_handle_t i2c_bus_get_handle(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_I2C_BUS_H */
