/**
 * @file    pose_device.c
 * @brief   SmartKB 姿态传感器设备驱动 —— MPU6050（6 轴 IMU）
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 当前状态：骨架（Stub）
 * ============================================================================
 *
 * 本文件目前只做了 I2C 设备探测——确认 MPU6050 在 0x68 地址上有应答。
 * 完整的 MPU6050 驱动还需要：
 *   1. 写寄存器唤醒芯片（MPU6050 上电默认是 Sleep 模式）
 *   2. 配置加速度计和陀螺仪量程
 *   3. 读取原始数据寄存器（ACCEL_XOUT_H/L, GYRO_XOUT_H/L 等）
 *   4. 姿态解算（加速度算 pitch/roll，陀螺仪互补滤波）
 *   5. 把解算结果通过队列发给 display task
 *
 * ============================================================================
 * I2C 共享总线
 * ============================================================================
 *
 * 本文件不自己创建 I2C 总线，而是通过 i2c_bus_get_handle()
 * 拿 components/i2c/i2c_bus.c 创建好的共享总线句柄。
 *
 * 如果本文件调用 i2c_new_master_bus() 自己建 I2C0：
 *   → 第二个调用 I2C0 的模块会报 ESP_ERR_INVALID_STATE
 *   → 因为同一个 I2C 端口只能被安装一次
 *
 * ============================================================================
 * I2C 探测 vs LCD Panel IO
 * ============================================================================
 *
 * 本文件用 i2c_master_probe() —— 只发设备地址看有没有 ACK。
 * display 用 esp_lcd_new_panel_io_i2c() —— 建立完整的命令/数据通信通道。
 *
 * 区别：
 *   i2c_master_probe()     = "喂？在吗？"（轻量级，只确认设备存在）
 *   esp_lcd_new_panel_io_i2c() = 建立持续通信通道（能发命令序列、刷位图）
 *
 * MPU6050 只需要 i2c_master_probe() 就够了，后续读取寄存器数据
 * 用 i2c_master_transmit_receive() 直接在 bus_handle 上操作。
 */

#include "pose_device.h"
#include "i2c_bus.h"       /* 共享 I2C0 总线：i2c_bus_get_handle() */
#include "esp_log.h"       /* ESP-IDF 日志库 */
#include "esp_err.h"       /* ESP-IDF 错误码 */

/* ---- 日志标签，串口输出时显示为 "[pose]" ---- */
static const char *TAG = "pose";

/**
 * @brief  初始化 MPU6050 姿态传感器（设备探测）
 *
 * 当前只做一件事：在 I2C0 总线上探测地址 0x68，确认 MPU6050 芯片存在。
 *
 * 调用链：
 *   vSchedInit()            （scheduler.c:87）
 *     └── pfnInit()         （taskTable[] 中本模块对应的 .pfnInit = pose_init）
 *       └── pose_init()     （本函数）
 *
 * 前置条件：i2c_bus_init() 已执行（由 scheduler 保证，在 Phase 2 之前）
 * 总线未就绪时：i2c_bus_get_handle() 返回 NULL → ESP_ERR_INVALID_STATE → 程序终止
 *
 * i2c_master_probe() 发送流程：
 *   1. Master 发 START
 *   2. Master 发 0x68 << 1 | 0（写方向）
 *   3. 等 MPU6050 拉低 SDA = ACK
 *      - 收到 ACK → 返回 ESP_OK
 *      - 超时无 ACK → 返回 ESP_ERR_NOT_FOUND → ESP_ERROR_CHECK 炸掉
 *   4. Master 发 STOP
 */
void pose_init(void)
{
    /*
     * 从共享 I2C 总线拿句柄。
     *
     * 这里不调用 i2c_new_master_bus() —— 总线已经由 i2c_bus.c 创建好了。
     * 咱只是拿到"车牌号"，然后在总线上和特定设备（0x68）通信。
     */
    i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();

    /*
     * 总线句柄为 NULL = i2c_bus_init() 还没调或调失败了。
     * ESP_ERROR_CHECK 会在返回值 != ESP_OK 时打印错误并终止程序。
     */
    ESP_ERROR_CHECK(bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE);

    /*
     * I2C 设备探测：在共享总线上向地址 0x68 发信号，看有没有 ACK 应答。
     *
     * 参数：
     *   bus_handle        — 共享 I2C0 总线句柄
     *   MPU6050_I2C_ADDR  — 0x68（MPU6050 7 位地址，AD0 引脚接 GND）
     *   I2C0_TIMEOUT_MS   — 100ms 超时
     *
     * 注意：i2c_master_probe 只确认"设备是否存在"，
     * 它不配置 MPU6050 的任何寄存器。
     */
    ESP_ERROR_CHECK(i2c_master_probe(bus_handle, MPU6050_I2C_ADDR,
                                     I2C0_TIMEOUT_MS));
    /*
     * %0x02X = 十六进制大写，至少两位，不足前面补 0。
     * 0x68 输出 "0x68"；0x0A 输出 "0x0A"。
     */
    ESP_LOGI(TAG, "initialized (I2C0, MPU6050 @ 0x%02X found)", MPU6050_I2C_ADDR);
}
