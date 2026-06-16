/**
 * @file    i2c_bus.c
 * @brief   SmartKB 共享 I2C0 总线 —— 实现
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 设计思路：单例模式（Singleton）的 C 语言版
 * ============================================================================
 *
 * 整个项目只有这一个文件调用 i2c_new_master_bus()。
 * 总线句柄存在 static 变量 s_i2c0_bus 中：
 *
 *   ┌─────────────────────────────────┐
 *   │ i2c_bus.c                       │
 *   │                                 │
 *   │  static s_i2c0_bus  ← 私有变量   │
 *   │         ↑                       │
 *   │  i2c_bus_init()  — 写入（创建）  │
 *   │  i2c_bus_get_handle() — 读取    │
 *   │         │                       │
 *   ├─────────│───────────────────────┤
 *   │ 外部    │ display_init()        │
 *   │         │ pose_init()           │
 *   │  只能通过 get_handle() 读取      │
 *   │  不能直接碰 s_i2c0_bus          │
 *   └─────────────────────────────────┘
 *
 * static 的三个作用在本文中的体现：
 *   1. s_i2c0_bus — 文件级全局变量，static = 仅本 .c 文件可见（封装）
 *   2. TAG        — static = 仅本文件可见（每个 .c 文件有自己的 TAG）
 *
 * i2c_bus_init() 的幂等性：
 *   第一次调用：s_i2c0_bus == NULL → 创建总线，写入句柄
 *   第二次调用：s_i2c0_bus != NULL → 直接 return ESP_OK，什么也不做
 *
 * ============================================================================
 * I2C 通信原理速查
 * ============================================================================
 *
 * 物理层：SCL（时钟）+ SDA（数据），开漏输出 + 上拉电阻。
 * 协议层：START → 7位地址 + R/W → ACK → 数据字节... → STOP。
 *
 * 每次通信都由 Master（ESP32）发起，先发设备地址，
 * 对应的 Slave 拉低 SDA 作为 ACK 应答。
 *
 * 引脚和地址统一在 main/config.h 中定义（单一事实来源）：
 *   I2C0_SCL_PIN  = GPIO_NUM_9
 *   I2C0_SDA_PIN  = GPIO_NUM_8
 *   OLED_I2C_ADDR = 0x3C
 *   MPU6050_I2C_ADDR = 0x68
 */

#include "i2c_bus.h"

#include "config.h"     /* 硬件配置：I2C0_SCL_PIN, I2C0_SDA_PIN, I2C0_CLK_SPEED 等 */
#include "esp_log.h"    /* ESP-IDF 日志库：ESP_LOGE / ESP_LOGW / ESP_LOGI / ESP_LOGD */

/* ---- 日志标签，串口输出时显示为 "[i2c_bus]" ---- */
static const char *TAG = "i2c_bus";

/**
 * @brief I2C0 总线句柄（静态全局变量 = 组件私有）
 *
 * static 修饰的文件级变量 = 只有 i2c_bus.c 能直接访问它。
 * 外部代码必须通过 i2c_bus_get_handle() 读取，无法直接修改。
 *
 * C 语言规定：文件级变量未初始化时自动填 0。
 * 对指针来说 0 = NULL，所以第一次调用 i2c_bus_init() 时 s_i2c0_bus 是 NULL。
 */
static i2c_master_bus_handle_t s_i2c0_bus;

/* ====================================================================
 * 公开 API 实现
 * ==================================================================== */

esp_err_t i2c_bus_init(void)
{
    /*
     * 幂等性检查：如果已经创建过了，直接返回成功。
     *
     * 这保证了即使未来某处代码重复调用了 i2c_bus_init()，
     * 也不会因为"重复安装同一个 I2C 端口"而崩溃。
     *
     * s_i2c0_bus 的初始值是 NULL（C 语言保证），所以第一次调用时
     * 条件为假，跳过 return，进入下面的创建流程。
     */
    if (s_i2c0_bus != NULL) {
        return ESP_OK;
    }

    /*
     * I2C 主机总线配置（C99 指定初始化器语法）
     *
     * .字段名 = 值  的写法可以按任意顺序排列，不需要背结构体字段顺序。
     * 未显式指定的字段自动填 0。
     */
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,   /* 时钟源：ESP32 默认 APB 时钟          */
        .i2c_port = I2C0_PORT,               /* I2C 端口号：0（ESP32-S3 有 I2C0/I2C1）*/
        .scl_io_num = I2C0_SCL_PIN,          /* SCL 引脚：GPIO9（来自原理图）          */
        .sda_io_num = I2C0_SDA_PIN,          /* SDA 引脚：GPIO8（来自原理图）          */
        .glitch_ignore_cnt = 7,              /* 毛刺过滤：7 个时钟周期内的尖峰被忽略    */
        .flags.enable_internal_pullup = true,/* 启用 ESP32 内部上拉电阻（~45kΩ 弱上拉）*/
    };

    /*
     * 创建 I2C 主机总线 —— 全项目唯一一次调用这个函数！
     *
     * 参数 1：&bus_cfg      — 配置结构体的地址（告诉函数"怎么建"）
     * 参数 2：&s_i2c0_bus   — 句柄变量的地址（函数把创建好的句柄写入这里）
     *
     * & 是取地址符。&s_i2c0_bus 传给函数的是"s_i2c0_bus 在内存中的地址"，
     * 函数内部通过指针间接写入，所以返回后 s_i2c0_bus 就有了值。
     *
     * ESP-IDF 内部做的事：
     *   1. 把 GPIO9 配置为 SCL 功能（开漏输出）
     *   2. 把 GPIO8 配置为 SDA 功能（开漏输出）
     *   3. 配置 I2C0 硬件控制器的时钟分频（→ 100kHz）
     *   4. 分配并初始化 I2C 主机控制块
     *   5. 把控制块指针写入 *(&s_i2c0_bus) = s_i2c0_bus
     */
    esp_err_t ret = i2c_new_master_bus(&bus_cfg, &s_i2c0_bus);
    if (ret != ESP_OK) {
        /* esp_err_to_name(ret) 把错误码转成可读字符串，如 "ESP_ERR_INVALID_STATE" */
        ESP_LOGE(TAG, "I2C0 bus create failed: %s", esp_err_to_name(ret));
        return ret;     /* 把错误码原样返回给调用者（scheduler），让它决定怎么处理 */
    }

    ESP_LOGI(TAG, "I2C0 initialized (SCL=%d, SDA=%d, %d Hz)",
             I2C0_SCL_PIN, I2C0_SDA_PIN, I2C0_CLK_SPEED);
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus_get_handle(void)
{
    /*
     * 直接返回内部句柄。
     *
     * 这个函数存在的意义是"封装"——外部代码只能通过它读取句柄，
     * 不能直接写 s_i2c0_bus = NULL 之类的危险操作。
     *
     * 如果 i2c_bus_init() 还没被调用，返回值是 NULL。
     * 调用者（display_init / pose_init）会检查 NULL 并报错。
     */
    return s_i2c0_bus;
}
