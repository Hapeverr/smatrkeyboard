/**
 * @file    pose_device.c
 * @brief   MPU6050 姿态传感器驱动 —— 实现
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 本文件做的事
 * ============================================================================
 *
 * 对外提供两个函数：pose_init() 和 pose_read_all()（接口见头文件）。
 *
 * 内部有 3 个 static 辅助函数：
 *   - read_be_i16()     大端序 2 字节 → int16_t 解码
 *   - pose_write_reg()  写一个 MPU6050 寄存器
 *   - pose_read_regs()  从指定起始地址连续读 N 个寄存器
 *
 * ============================================================================
 * 关键设计决策
 * ============================================================================
 *
 * 1. 设备句柄 vs 总线句柄
 *    ESP-IDF v5 的 I2C 驱动区分两种句柄：
 *      i2c_master_bus_handle_t   — 总线句柄（物理 I2C0 的拥有者）
 *      i2c_master_dev_handle_t   — 设备句柄（总线上某个从设备的代表）
 *    i2c_master_transmit() / i2c_master_transmit_receive() 只接受设备句柄！
 *    所以本文件在 pose_init() 里用 i2c_master_bus_add_device() 注册 MPU6050，
 *    之后所有读写都用 s_mpu6050_dev（设备句柄），不用 bus_handle（总线句柄）。
 *
 * 2. 14 字节连续读取
 *    pose_read_all() 从寄存器 0x3B（ACCEL_XOUT_H）开始一次读 14 字节：
 *      [0-1]   加速度 X    [2-3]   加速度 Y    [4-5]   加速度 Z
 *      [6-7]   温度（跳过） [8-9]   陀螺仪 X    [10-11] 陀螺仪 Y
 *      [12-13] 陀螺仪 Z
 *    中间的温度数据被读出来但不解析——跳过 2 字节再发一次 I2C 命令反而更慢。
 *
 * 3. MPU6050 上电默认是睡眠模式
 *    I2C 探测能成功（芯片会应答地址），但数据寄存器全是 0。
 *    必须写 PWR_MGMT_1 = 0x00 才能真正开始采集传感器数据。
 */

#include "pose_device.h"

#include "config.h"              /* I2C0_TIMEOUT_MS, MPU6050_I2C_ADDR, I2C0_CLK_SPEED */
#include "driver/i2c_master.h"   /* i2c_master_dev_handle_t, i2c_master_transmit, ... */
#include "esp_err.h"             /* ESP_OK, ESP_ERR_INVALID_ARG, esp_err_to_name */
#include "esp_log.h"             /* ESP_LOGI, ESP_LOGW, ESP_LOGE */
#include "i2c_bus.h"             /* i2c_bus_get_handle() — 拿共享 I2C0 总线句柄 */
#include <stdbool.h>
#include <stddef.h>              /* NULL, size_t */

/* ---- 日志标签，串口输出显示 "[pose]" ---- */
static const char *TAG = "pose";

/* ====================================================================
 * MPU6050 寄存器地址（只定义本文件用到的）
 * ==================================================================== */

#define MPU6050_REG_ACCEL_XOUT_H 0x3B   /**< 加速度 X 高字节（从这里开始连续 14 字节） */
#define MPU6050_REG_PWR_MGMT_1   0x6B   /**< 电源管理 1：bit6 控制睡眠模式           */
#define MPU6050_REG_GYRO_CONFIG  0x1B   /**< 陀螺仪配置：bit4-bit3 设量程             */
#define MPU6050_REG_ACCEL_CONFIG 0x1C   /**< 加速度计配置：bit4-bit3 设量程           */
#define MPU6050_REG_WHO_AM_I     0x75

/* ====================================================================
 * 配置值（写寄存器用）
 * ==================================================================== */

#define MPU6050_PWR_WAKE         0x00   /**< 唤醒芯片：清 bit6 退出睡眠              */
#define MPU6050_GYRO_FS_250DPS   0x00   /**< 陀螺仪量程 ±250°/s（FS_SEL = 0）        */
#define MPU6050_ACCEL_FS_2G      0x00   /**< 加速度计量程 ±2g（AFS_SEL = 0）         */
#define MPU6050_RAW_FRAME_BYTES  14     /**< 一次读取的连续寄存器字节数               */
#define MPU6050_WHO_AM_I_VALUE   0x68

/* ====================================================================
 * 静态全局变量
 * ==================================================================== */

/**
 * @brief MPU6050 的 I2C 设备句柄（static = 仅本文件可见）
 *
 * 由 pose_init() 通过 i2c_master_bus_add_device() 创建，
 * 之后所有 I2C 读写都用这个句柄。
 *
 * 初始值为 NULL（C 语言保证），pose_read_all() 会检查它是否非空。
 */
static i2c_master_dev_handle_t s_mpu6050_dev;
static bool s_mpu6050_online;
static uint8_t s_mpu6050_addr = MPU6050_I2C_ADDR;
#if SMARTKB_POSE_I2C_SCAN_ON_INIT
static bool s_i2c_scan_logged;
#endif

/* ====================================================================
 * 内部辅助函数（static = 外部不可见）
 * ==================================================================== */

/**
 * @brief  大端序 2 字节 → 有符号 16 位整数
 *
 * MPU6050 每个轴的数据占 2 个寄存器（高字节 + 低字节），
 * 高字节在前（big-endian）。
 *
 * @code
 *   buf[0]=0x0F, buf[1]=0xA0 → (0x0F << 8) | 0xA0 = 0x0FA0 = 4000
 * @endcode
 *
 * @param buf  指向连续 2 字节的指针
 * @return     解码后的 int16_t 值
 */
static int16_t read_be_i16(const uint8_t *buf)
{
    /*
     * 先转 uint16_t 做位运算，再转 int16_t 保留符号。
     *
     * 为什么要显式转 uint16_t？
     * C 语言中 uint8_t << 8 会被整型提升为 int，如果最高位是 1 可能出问题。
     * 显式转 uint16_t 保证位宽够，然后再转回 int16_t 解释符号位。
     */
    return (int16_t)((uint16_t)buf[0] << 8 | buf[1]);
}

/**
 * @brief  写一个字节到 MPU6050 的指定寄存器
 *
 * I2C 写寄存器标准格式：
 *   Master → Slave: [寄存器地址, 数据]
 *
 * @param reg    目标寄存器地址（如 0x6B = PWR_MGMT_1）
 * @param value  要写入的值（如 0x00 = 唤醒）
 * @return       ESP_OK 成功，否则为 ESP-IDF I2C 错误码
 */
static esp_err_t pose_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t tx_buf[] = {reg, value};                     /* [寄存器地址, 数据] */
    return i2c_master_transmit(s_mpu6050_dev,             /* 用设备句柄！      */
                                tx_buf, sizeof(tx_buf),   /* 发 2 字节         */
                                I2C0_TIMEOUT_MS);         /* 超时 100ms        */
}

/**
 * @brief  连续读 MPU6050 的 N 个寄存器
 *
 * I2C 读寄存器标准格式（两步）：
 *   1. Master → Slave: [起始寄存器地址]          （告诉芯片"从哪开始读"）
 *   2. Slave  → Master: [数据0, 数据1, ..., 数据N-1] （芯片把连续数据吐出来）
 *
 * 这两步在 ESP-IDF v5 里由 i2c_master_transmit_receive() 一个函数完成。
 *
 * @param start_reg  起始寄存器地址（如 0x3B = ACCEL_XOUT_H）
 * @param[out] data  接收缓冲区指针（调用者分配）
 * @param len        要读的字节数
 * @return           ESP_OK 成功，否则为 I2C 错误码
 */
static esp_err_t pose_read_regs(uint8_t start_reg, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(s_mpu6050_dev,      /* 用设备句柄！     */
                                        &start_reg, 1,      /* 先发 1 字节地址  */
                                        data, len,           /* 再收 len 字节    */
                                        I2C0_TIMEOUT_MS);    /* 超时 100ms       */
}

static void pose_log_i2c_scan_once(i2c_master_bus_handle_t bus_handle)
{
#if SMARTKB_POSE_I2C_SCAN_ON_INIT
    if (s_i2c_scan_logged) {
        return;
    }
    s_i2c_scan_logged = true;

    ESP_LOGI(TAG, "I2C scan begin (7-bit, 0x03..0x77)");
    uint8_t found_count = 0;
    for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
        esp_err_t ret = i2c_master_probe(bus_handle, addr, I2C0_TIMEOUT_MS);
        if (ret == ESP_OK) {
            found_count++;
            ESP_LOGI(TAG, "I2C scan found 0x%02X", addr);
        }
    }
    ESP_LOGI(TAG, "I2C scan done, found %u device(s)", found_count);
#else
    (void)bus_handle;
#endif
}

static esp_err_t pose_select_i2c_address(i2c_master_bus_handle_t bus_handle)
{
    const uint8_t addrs[] = {MPU6050_I2C_ADDR, MPU6050_I2C_ALT_ADDR};
    esp_err_t first_ret = ESP_ERR_NOT_FOUND;

    for (size_t i = 0; i < sizeof(addrs) / sizeof(addrs[0]); i++) {
        esp_err_t ret = i2c_master_probe(bus_handle, addrs[i],
                                         I2C0_TIMEOUT_MS);
        ESP_LOGI(TAG, "I2C probe 0x%02X: %s", addrs[i],
                 esp_err_to_name(ret));
        if (ret == ESP_OK) {
            s_mpu6050_addr = addrs[i];
            return ESP_OK;
        }
        if (i == 0) {
            first_ret = ret;
        }
    }

    ESP_LOGE(TAG, "MPU6050 not found at 0x%02X or 0x%02X",
             MPU6050_I2C_ADDR, MPU6050_I2C_ALT_ADDR);
    return first_ret;
}

/* ====================================================================
 * 公开 API 实现
 * ==================================================================== */

/**
 * 初始化流程：
 *   1. 拿共享 I2C0 总线句柄 ← i2c_bus_get_handle()
 *   2. 注册 MPU6050 设备     ← i2c_master_bus_add_device()
 *   3. 唤醒芯片             ← 写 PWR_MGMT_1 = 0x00
 *   4. 配置加速度计量程      ← 写 ACCEL_CONFIG = 0x00 (±2g)
 *   5. 配置陀螺仪量程        ← 写 GYRO_CONFIG = 0x00 (±250°/s)
 *
 * 其中步骤 2 只在第一次调用时执行（s_mpu6050_dev == NULL），
 * 步骤 3-5 每次调用都执行（寄存器写入是幂等的，多写几次无害）。
 */
void pose_init(void)
{
    /* ---- 步骤 1：拿共享 I2C0 总线句柄 ---- */
    i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();
    /*
     * ESP_ERROR_CHECK 宏：如果参数不是 ESP_OK，打印错误并 abort()。
     * bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE 的意思：
     *   如果 bus_handle 是 NULL（总线还没初始化）→ 返回 INVALID_STATE → 崩溃
     *   如果 bus_handle 非空                          → 返回 ESP_OK        → 继续
     */
    if (bus_handle == NULL) {
        ESP_LOGE(TAG, "I2C bus is not initialized");
        s_mpu6050_online = false;
        return;
    }

    pose_log_i2c_scan_once(bus_handle);

    esp_err_t ret = pose_select_i2c_address(bus_handle);
    if (ret != ESP_OK) {
        s_mpu6050_online = false;
        return;
    }

    /* ---- 步骤 2：注册 MPU6050 设备（只做一次） ---- */
    if (s_mpu6050_dev == NULL) {
        /*
         * I2C 设备配置（C99 指定初始化器语法，按字段名赋值，不用背顺序）：
         *   .dev_addr_length = I2C_ADDR_BIT_LEN_7  → 7 位地址（MPU6050 地址 0x68）
         *   .device_address  = 0x68                → MPU6050 的 I2C 从机地址
         *   .scl_speed_hz    = 100000              → 100 kHz 标准模式
         */
        i2c_device_config_t dev_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = s_mpu6050_addr,
            .scl_speed_hz = I2C0_CLK_SPEED,
        };
        /*
         * i2c_master_bus_add_device() 把 MPU6050 "挂"到共享总线上：
         *   参数 1：bus_handle      — 挂在哪根总线上（I2C0）
         *   参数 2：&dev_cfg        — 设备配置（地址、速度）
         *   参数 3：&s_mpu6050_dev  — 输出：创建好的设备句柄写到这里
         *
         * 之后所有 I2C 读写都通过 s_mpu6050_dev，不再需要 bus_handle。
         */
        ret = i2c_master_bus_add_device(bus_handle, &dev_cfg, &s_mpu6050_dev);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "MPU6050 add device failed: %s",
                     esp_err_to_name(ret));
            s_mpu6050_online = false;
            return;
        }
    }

    uint8_t who_am_i = 0;
    ret = pose_read_regs(MPU6050_REG_WHO_AM_I, &who_am_i, sizeof(who_am_i));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MPU6050 WHO_AM_I read failed: %s", esp_err_to_name(ret));
        s_mpu6050_online = false;
        return;
    }
    ESP_LOGI(TAG, "MPU6050 WHO_AM_I: 0x%02X", who_am_i);
    if (who_am_i != MPU6050_WHO_AM_I_VALUE) {
        ESP_LOGE(TAG, "unexpected WHO_AM_I 0x%02X, expected 0x%02X",
                 who_am_i, MPU6050_WHO_AM_I_VALUE);
        s_mpu6050_online = false;
        return;
    }

    /* ---- 步骤 3-5：写寄存器配置芯片 ---- */
    ret = pose_write_reg(MPU6050_REG_PWR_MGMT_1, MPU6050_PWR_WAKE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MPU6050 wake failed: %s", esp_err_to_name(ret));
        s_mpu6050_online = false;
        return;
    }

    ret = pose_write_reg(MPU6050_REG_ACCEL_CONFIG, MPU6050_ACCEL_FS_2G);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MPU6050 accel config failed: %s", esp_err_to_name(ret));
        s_mpu6050_online = false;
        return;
    }

    ret = pose_write_reg(MPU6050_REG_GYRO_CONFIG, MPU6050_GYRO_FS_250DPS);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MPU6050 gyro config failed: %s", esp_err_to_name(ret));
        s_mpu6050_online = false;
        return;
    }

    s_mpu6050_online = true;
    ESP_LOGI(TAG, "initialized (MPU6050 @ 0x%02X, +/-2g, +/-250dps)",
             s_mpu6050_addr);
}

/**
 * 读取流程：
 *   1. 参数校验 → raw 非空、设备已初始化
 *   2. 从 0x3B 连续读 14 字节
 *   3. 按大端序解码 6 轴数据（跳过中间 2 字节温度）
 *
 * 寄存器布局速查（14 字节）：
 *   [0-1]   ACCEL_X  [2-3]   ACCEL_Y  [4-5]   ACCEL_Z
 *   [6-7]   TEMP     （跳过）
 *   [8-9]   GYRO_X   [10-11] GYRO_Y   [12-13] GYRO_Z
 */
esp_err_t pose_read_all(pose_raw_data_t *raw)
{
    /* ---- 参数校验：调用者必须给一个有效的指针 ---- */
    if (raw == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    /* ---- 状态校验：pose_init() 必须已经调过 ---- */
    if (s_mpu6050_dev == NULL || !s_mpu6050_online) {
        return ESP_ERR_INVALID_STATE;
    }

    /* ---- 14 字节连续读取 ---- */
    uint8_t buf[MPU6050_RAW_FRAME_BYTES];                       /* 栈上分配 14 字节缓冲区 */
    esp_err_t ret = pose_read_regs(MPU6050_REG_ACCEL_XOUT_H,    /* 从 0x3B 开始读        */
                                    buf, sizeof(buf));
    if (ret != ESP_OK) {
        return ret;                                              /* I2C 出错，直接返回      */
    }

    /* ---- 大端序解码 6 轴原始数据 ---- */
    raw->accel_x = read_be_i16(&buf[0]);   /* buf[0-1]  → 加速度 X */
    raw->accel_y = read_be_i16(&buf[2]);   /* buf[2-3]  → 加速度 Y */
    raw->accel_z = read_be_i16(&buf[4]);   /* buf[4-5]  → 加速度 Z */
    /* buf[6-7] 跳过（温度） */
    raw->gyro_x = read_be_i16(&buf[8]);    /* buf[8-9]  → 陀螺仪 X */
    raw->gyro_y = read_be_i16(&buf[10]);   /* buf[10-11] → 陀螺仪 Y */
    raw->gyro_z = read_be_i16(&buf[12]);   /* buf[12-13] → 陀螺仪 Z */

    return ESP_OK;
}
