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
#define COL_NUM  16  /* TODO: confirm with hardware team */

/* Row GPIO pins — output, one per row. */
#define ROW_GPIO_0  GPIO_NUM_1   /* TODO: confirm pin */
#define ROW_GPIO_1  GPIO_NUM_2   /* TODO: confirm pin */
#define ROW_GPIO_2  GPIO_NUM_3   /* TODO: confirm pin */
#define ROW_GPIO_3  GPIO_NUM_4   /* TODO: confirm pin */
#define ROW_GPIO_4  GPIO_NUM_5   /* TODO: confirm pin */
#define ROW_GPIO_5  GPIO_NUM_6   /* TODO: confirm pin */

/* Column GPIO pins — input with pull-up, one per column. */
#define COL_GPIO_0   GPIO_NUM_10  /* TODO: confirm pin */
#define COL_GPIO_1   GPIO_NUM_11  /* TODO: confirm pin */
#define COL_GPIO_2   GPIO_NUM_12  /* TODO: confirm pin */
#define COL_GPIO_3   GPIO_NUM_13  /* TODO: confirm pin */
#define COL_GPIO_4   GPIO_NUM_14  /* TODO: confirm pin */
#define COL_GPIO_5   GPIO_NUM_15  /* TODO: confirm pin */
#define COL_GPIO_6   GPIO_NUM_16  /* TODO: confirm pin */
#define COL_GPIO_7   GPIO_NUM_17  /* TODO: confirm pin */
#define COL_GPIO_8   GPIO_NUM_18  /* TODO: confirm pin */
#define COL_GPIO_9   GPIO_NUM_19  /* TODO: confirm pin */
#define COL_GPIO_10  GPIO_NUM_20  /* TODO: confirm pin */
#define COL_GPIO_11  GPIO_NUM_21  /* TODO: confirm pin */
#define COL_GPIO_12  GPIO_NUM_26  /* TODO: confirm pin (skip 22-25 strapping) */
#define COL_GPIO_13  GPIO_NUM_27  /* TODO: confirm pin */
#define COL_GPIO_14  GPIO_NUM_28  /* TODO: confirm pin */
#define COL_GPIO_15  GPIO_NUM_29  /* TODO: confirm pin */

/* Convenience arrays for bulk GPIO configuration. */
#define ROW_PINS  {ROW_GPIO_0, ROW_GPIO_1, ROW_GPIO_2, \
                   ROW_GPIO_3, ROW_GPIO_4, ROW_GPIO_5}
#define COL_PINS  {COL_GPIO_0,  COL_GPIO_1,  COL_GPIO_2,  COL_GPIO_3,  \
                   COL_GPIO_4,  COL_GPIO_5,  COL_GPIO_6,  COL_GPIO_7,  \
                   COL_GPIO_8,  COL_GPIO_9,  COL_GPIO_10, COL_GPIO_11, \
                   COL_GPIO_12, COL_GPIO_13, COL_GPIO_14, COL_GPIO_15}

/* Scan interval — 5ms per FreeRTOS tick, also serves as debounce. */
#define KEYBOARD_SCAN_MS  5

/* ------------------------------------------------------------------------
 * I2C0 Bus — shared by SSD1306 OLED + MPU6050 IMU
 * ------------------------------------------------------------------------ */

#define I2C0_SCL_PIN      GPIO_NUM_39  /* TODO: confirm pin */
#define I2C0_SDA_PIN      GPIO_NUM_38  /* TODO: confirm pin */
#define I2C0_CLK_SPEED    100000       /* Hz — 100 kHz standard mode */
#define I2C0_PORT         0           /* i2c_port_num_t: I2C_NUM_0 */
#define I2C0_TIMEOUT_MS   100

/* Device addresses (7-bit). */
#define OLED_I2C_ADDR      0x3C
#define MPU6050_I2C_ADDR   0x68

/* ------------------------------------------------------------------------
 * Buzzer — LEDC PWM
 * ------------------------------------------------------------------------ */

#define BUZZER_GPIO        GPIO_NUM_21  /* TODO: confirm pin */
#define BUZZER_LEDC_TIMER  LEDC_TIMER_0
#define BUZZER_LEDC_CH     LEDC_CHANNEL_0
#define BUZZER_LEDC_MODE   LEDC_LOW_SPEED_MODE
#define BUZZER_LEDC_FREQ   1000         /* Hz */
#define BUZZER_LEDC_RES    LEDC_TIMER_8_BIT

/* ------------------------------------------------------------------------
 * WiFi Station Configuration (placeholders)
 * ------------------------------------------------------------------------ */

#define WIFI_SSID      "YOUR_SSID"        /* TODO: configure */
#define WIFI_PASSWORD  "YOUR_PASSWORD"    /* TODO: configure */

/* ------------------------------------------------------------------------
 * NVS Partition
 * ------------------------------------------------------------------------ */

#define NVS_PARTITION_NAME  "smartkb"

/* ========================================================================
 * Shared Data Types — used across tasks via Queues
 * ======================================================================== */

/** A single key-press/release event from the keyboard scanner. */
typedef struct {
    uint8_t row;
    uint8_t col;
    bool    pressed;
} keyboard_event_t;

/** IMU orientation data from MPU6050. */
typedef struct {
    float pitch;
    float roll;
    float yaw;
} pose_data_t;

/** Generic display message (e.g. status text from WiFi task). */
typedef struct {
    char text[64];
} display_msg_t;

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
    SchedQueueMax                   /**< 队列总数，用于边界检查    */
} emSchedQueueIdTdf;

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CONFIG_H */
