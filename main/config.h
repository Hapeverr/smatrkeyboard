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

/* Matrix dimensions (68 keys → 8r × 9c max).  Exact values TBD. */
#define ROW_NUM  8   /* TODO: confirm with hardware team */
#define COL_NUM  9   /* TODO: confirm with hardware team */

/* Row GPIO pins — all GPIO values are gpio_num_t (int). */
#define ROW_GPIO_0  GPIO_NUM_1   /* TODO: confirm pin */
#define ROW_GPIO_1  GPIO_NUM_2   /* TODO: confirm pin */
#define ROW_GPIO_2  GPIO_NUM_3   /* TODO: confirm pin */
#define ROW_GPIO_3  GPIO_NUM_4   /* TODO: confirm pin */
#define ROW_GPIO_4  GPIO_NUM_5   /* TODO: confirm pin */
#define ROW_GPIO_5  GPIO_NUM_6   /* TODO: confirm pin */
#define ROW_GPIO_6  GPIO_NUM_7   /* TODO: confirm pin */
#define ROW_GPIO_7  GPIO_NUM_8   /* TODO: confirm pin */

/* Column GPIO pins. */
#define COL_GPIO_0  GPIO_NUM_10  /* TODO: confirm pin */
#define COL_GPIO_1  GPIO_NUM_11  /* TODO: confirm pin */
#define COL_GPIO_2  GPIO_NUM_12  /* TODO: confirm pin */
#define COL_GPIO_3  GPIO_NUM_13  /* TODO: confirm pin */
#define COL_GPIO_4  GPIO_NUM_14  /* TODO: confirm pin */
#define COL_GPIO_5  GPIO_NUM_15  /* TODO: confirm pin */
#define COL_GPIO_6  GPIO_NUM_16  /* TODO: confirm pin */
#define COL_GPIO_7  GPIO_NUM_17  /* TODO: confirm pin */
#define COL_GPIO_8  GPIO_NUM_18  /* TODO: confirm pin */

/* Convenience arrays for bulk GPIO configuration. */
#define ROW_PINS  {ROW_GPIO_0, ROW_GPIO_1, ROW_GPIO_2, ROW_GPIO_3, \
                   ROW_GPIO_4, ROW_GPIO_5, ROW_GPIO_6, ROW_GPIO_7}
#define COL_PINS  {COL_GPIO_0, COL_GPIO_1, COL_GPIO_2, COL_GPIO_3, \
                   COL_GPIO_4, COL_GPIO_5, COL_GPIO_6, COL_GPIO_7, COL_GPIO_8}

/* Debounce (ms). */
#define KEYBOARD_DEBOUNCE_MS  5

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
 * FreeRTOS Task Stack Sizes (bytes)
 * ------------------------------------------------------------------------ */

#define KEYBOARD_STACK_SIZE   4096
#define DISPLAY_STACK_SIZE    4096
#define POSE_STACK_SIZE       4096
#define HID_STACK_SIZE        4096
#define BUZZER_STACK_SIZE     2048
#define WIFI_STACK_SIZE       8192
#define STATS_STACK_SIZE      4096

/* ------------------------------------------------------------------------
 * FreeRTOS Task Priorities (higher number = higher priority)
 * ------------------------------------------------------------------------ */

#define KEYBOARD_PRIORITY  5
#define HID_PRIORITY       5
#define DISPLAY_PRIORITY   3
#define POSE_PRIORITY      3
#define STATS_PRIORITY     3
#define BUZZER_PRIORITY    2
#define WIFI_PRIORITY      2

/* ------------------------------------------------------------------------
 * Queue Sizes (number of items)
 * ------------------------------------------------------------------------ */

#define KEYBOARD_STATS_QUEUE_SIZE    32
#define KEYBOARD_HID_QUEUE_SIZE      32
#define KEYBOARD_DISPLAY_QUEUE_SIZE  16
#define POSE_DISPLAY_QUEUE_SIZE      16
#define WIFI_DISPLAY_QUEUE_SIZE      8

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

/** Bundle of all inter-task queues, passed to every task. */
typedef struct {
    QueueHandle_t q_keyboard_stats;
    QueueHandle_t q_keyboard_hid;
    QueueHandle_t q_keyboard_display;
    QueueHandle_t q_pose_display;
    QueueHandle_t q_wifi_display;
} task_context_t;

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_CONFIG_H */
