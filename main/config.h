#ifndef SMARTKB_CONFIG_H
#define SMARTKB_CONFIG_H

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "hal/gpio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================
 * SmartKB Hardware Configuration — SINGLE SOURCE OF TRUTH
 *
 * When the hardware team finalises pin assignments, edit ONLY this file.
 * All component code reads from these macros; no other file should contain
 * hardcoded pin numbers, addresses, or timing values.
 * ======================================================================== */

/* ------------------------------------------------------------------------
 * Keyboard Matrix
 * ------------------------------------------------------------------------ */

/* Matrix dimensions (6 rows × 16 cols = 96 keys max). */
#define ROW_NUM  6   /* TODO: confirm with hardware team */
#define COL_NUM  17

/* Row GPIO pins — output, one per row. */
#define ROW_GPIO_0  GPIO_NUM_1
#define ROW_GPIO_1  GPIO_NUM_2
#define ROW_GPIO_2  GPIO_NUM_3
#define ROW_GPIO_3  GPIO_NUM_4
#define ROW_GPIO_4  GPIO_NUM_5
#define ROW_GPIO_5  GPIO_NUM_6

/* Column GPIO pins — input with pull-up, one per column. */
#define COL_GPIO_0   GPIO_NUM_11
#define COL_GPIO_1   GPIO_NUM_12
#define COL_GPIO_2   GPIO_NUM_13
#define COL_GPIO_3   GPIO_NUM_14
#define COL_GPIO_4   GPIO_NUM_15
#define COL_GPIO_5   GPIO_NUM_16
#define COL_GPIO_6   GPIO_NUM_17
#define COL_GPIO_7   GPIO_NUM_18
#define COL_GPIO_8   GPIO_NUM_21
#define COL_GPIO_9   GPIO_NUM_35
#define COL_GPIO_10  GPIO_NUM_36
#define COL_GPIO_11  GPIO_NUM_37
#define COL_GPIO_12  GPIO_NUM_38
#define COL_GPIO_13  GPIO_NUM_39
#define COL_GPIO_14  GPIO_NUM_40
#define COL_GPIO_15  GPIO_NUM_41
#define COL_GPIO_16  GPIO_NUM_42

/* Convenience arrays for bulk GPIO configuration. */
#define ROW_PINS  {ROW_GPIO_0, ROW_GPIO_1, ROW_GPIO_2, \
                   ROW_GPIO_3, ROW_GPIO_4, ROW_GPIO_5}
#define COL_PINS  {COL_GPIO_0,  COL_GPIO_1,  COL_GPIO_2,  COL_GPIO_3,  \
                   COL_GPIO_4,  COL_GPIO_5,  COL_GPIO_6,  COL_GPIO_7,  \
                   COL_GPIO_8,  COL_GPIO_9,  COL_GPIO_10, COL_GPIO_11, \
                   COL_GPIO_12, COL_GPIO_13, COL_GPIO_14, COL_GPIO_15, \
                   COL_GPIO_16}

/* Scan interval. With CONFIG_FREERTOS_HZ=100, one tick is 10ms. */
#define KEYBOARD_SCAN_MS  10

/* Delay after driving a row low before reading columns, for matrix settle. */
#define KEYBOARD_ROW_SETTLE_US  50U

/* ------------------------------------------------------------------------
 * I2C0 Bus — shared by SSD1309 OLED + MPU6050 IMU
 * ------------------------------------------------------------------------ */

#define I2C0_SCL_PIN      GPIO_NUM_9
#define I2C0_SDA_PIN      GPIO_NUM_8
#define I2C0_CLK_SPEED    400000       /* Hz — 400 kHz fast mode（OLED 动画流畅，MPU6050 兼容） */
#define I2C0_PORT         0           /* i2c_port_num_t: I2C_NUM_0 */
#define I2C0_TIMEOUT_MS   100

/* Device addresses (7-bit). */
#define OLED_I2C_ADDR      0x3C
#define MPU6050_I2C_ADDR   0x68
#define MPU6050_I2C_ALT_ADDR  0x69

/* ------------------------------------------------------------------------
 * Pose / posture warning
 * ------------------------------------------------------------------------ */

#define SMARTKB_POSE_ENABLED        1
#define SMARTKB_POSE_I2C_SCAN_ON_INIT  0
#define POSE_ACCEL_X_SIGN           1
#define POSE_ACCEL_Y_SIGN           1
#define POSE_ACCEL_Z_SIGN           -1
#define POSE_TASK_PERIOD_MS         100U
#define POSE_WARNING_DEG            15.0f
#define POSE_WARNING_STREAK_COUNT   2U
#define POSE_WARNING_BEEP_MS        400U
#define POSE_WARNING_COOLDOWN_MS    5000U

/* ------------------------------------------------------------------------
 * Buzzer — LEDC PWM
 * ------------------------------------------------------------------------ */

#define BUZZER_GPIO        GPIO_NUM_10
#define BUZZER_LEDC_TIMER  LEDC_TIMER_0
#define BUZZER_LEDC_CH     LEDC_CHANNEL_0
#define BUZZER_LEDC_MODE   LEDC_LOW_SPEED_MODE
#define BUZZER_LEDC_FREQ   1000         /* Hz */
#define BUZZER_LEDC_RES    LEDC_TIMER_8_BIT
#define SMARTKB_BUZZER_BOOT_TEST       1
#define BUZZER_BOOT_TEST_FREQ_HZ       4000U
#define BUZZER_BOOT_TEST_DURATION_MS   200U
#define BUZZER_BOOT_TEST_DUTY_PERCENT  50U

/* ------------------------------------------------------------------------
 * RGB LED - WS2812B single-wire LED
 * ------------------------------------------------------------------------ */

#define RGB_GPIO                     GPIO_NUM_47
#define RGB_LED_COUNT                (ROW_NUM * COL_NUM)
#define RGB_RMT_RESOLUTION_HZ        10000000U
#define RGB_TASK_TICK_MS             20U
#define RGB_DEFAULT_EFFECT_PERIOD_MS 1000U
#define RGB_DEFAULT_BRIGHTNESS       13U
#define RGB_BRIGHTNESS_MAX           255U

/* Temporary hardware bring-up switch: light RGB red at boot without Fn/queue. */
#define SMARTKB_RGB_BOOT_TEST        0

/* ------------------------------------------------------------------------
 * WiFi Station Configuration (placeholders)
 * ------------------------------------------------------------------------ */

#define WIFI_SSID      "YOUR_WIFI_SSID"      /* 通过 WebUI/WiFi CFG 配置，或首次启动时写入 NVS */
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"  /* 不要在此提交真实密码！运行时优先读 NVS */
#define WIFI_MAX_RETRY 5                  /* STA reconnect attempts */

/* ------------------------------------------------------------------------
 * NVS Partition
 * ------------------------------------------------------------------------ */

#define NVS_PARTITION_NAME  "smartkb"

/* ========================================================================
 * Shared Data Types — used across tasks via Queues
 * ======================================================================== */

/** IMU orientation data from MPU6050. */
typedef struct {
    float pitch;
    float roll;
    float yaw;
    float tilt;
} pose_data_t;

/** Generic display message (e.g. status text from WiFi task). */
typedef struct {
    char text[64];
} display_msg_t;

/** CFG 配置命令 — 由 cdc_app 解析 CFG:* 后通过 qhCfgCommand 发给 cfg_app。 */
typedef struct {
    char nvs_key[32];       /**< NVS 键名（如 "api_key", "api_endpoint"） */
    char nvs_value[256];    /**< NVS 值（如 "sk-xxx", "https://..."）   */
} cfg_command_t;

typedef enum {
    AI_ACTION_TRANSLATE = 0,
    AI_ACTION_EXPLAIN_CODE,
    AI_ACTION_SUMMARIZE_TEXT,
    AI_ACTION_CHAT,
} ai_action_t;

/** AI 请求 — 发送到 qhAiTranslate 队列 */
typedef struct {
    ai_action_t action;        /**< AI action: translate / explain / summarize / chat */
    char text[512];            /**< 待处理的剪贴板文本                    */
    TaskHandle_t caller;       /**< 调用方 task 句柄（预留回调通知）        */
} ai_request_t;

/* ========================================================================
 * Queue Context & ID — SmartKB project-specific
 * ======================================================================== */

/**
 * @brief 任务间共享的队列句柄集合（"篮子"）
 *
 * 所有队列句柄（qh = queue handle）集中存放。
 * 创建 FreeRTOS task 时作为唯一参数传入。
 */
typedef struct {
    QueueHandle_t qhKeyboardStats;      /**< 键盘 → WPM 统计队列        */
    QueueHandle_t qhKeyboardHid;        /**< 键盘 → USB HID 报告队列    */
    QueueHandle_t qhKeyboardDisplay;    /**< 键盘 → OLED 显示队列       */
    QueueHandle_t qhPoseDisplay;        /**< 姿态传感器 → OLED 显示队列  */
    QueueHandle_t qhWifiDisplay;        /**< WiFi 状态 → OLED 显示队列   */
    QueueHandle_t qhBuzzerCommand;      /**< App 报警命令 → 蜂鸣器队列    */
    QueueHandle_t qhRgbCommand;         /**< App 灯效命令 → RGB 队列      */
    QueueHandle_t qhCfgCommand;         /**< CDC 配置命令 → CFG 队列      */
    QueueHandle_t qhAiTranslate;        /**< AI 翻译请求队列              */
} stSchedCtxTdf;

/**
 * @brief 队列索引枚举
 *
 * 给 queueTable[] 的每一行分配语义化编号，
 * scheduler.c 中用此编号把队列句柄填到 stSchedCtxTdf 的正确字段。
 */
typedef enum {
    SchedQueueKbdStats = 0,         /**< 键盘 → 统计            */
    SchedQueueKbdHid,               /**< 键盘 → USB HID         */
    SchedQueueKbdDisplay,           /**< 键盘 → 屏幕            */
    SchedQueuePoseDisplay,          /**< 姿态   → 屏幕            */
    SchedQueueWifiDisplay,          /**< WiFi   → 屏幕            */
    SchedQueueBuzzerCommand,        /**< App    → 蜂鸣器          */
    SchedQueueRgbCommand,           /**< App    → RGB             */
    SchedQueueCfgCommand,           /**< CDC    → CFG 配置         */
    SchedQueueAiTranslate,          /**< AI 翻译请求队列              */
    SchedQueueMax                   /**< 队列总数，用于边界检查    */
} emSchedQueueIdTdf;

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CONFIG_H */
