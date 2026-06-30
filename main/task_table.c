/**
 * @file    task_table.c
 * @brief   SmartKB 任务配置表 — 声明式定义所有 task 和 queue
 * @author  hapever
 * @date    2026-05-30
 *
 * 对标 STM32 裸机的 scheduler[] 静态数组。
 * 添加新模块只需在 taskTable[] / queueTable[] 中加一行。
 */

#include "config.h"
#include "task_table.h"

#include "keyboard_device.h"
#include "display_device.h"
#include "pose_device.h"
#include "hid_device.h"
#include "buzzer_device.h"
#include "wifi_device.h"
#include "stats_device.h"
#include "rgb_device.h"
#include "cdc_device.h"

#include "keyboard_app.h"
#include "display_app.h"
#include "pose_app.h"
#include "hid_app.h"
#include "buzzer_app.h"
#include "wifi_app.h"
#include "stats_app.h"
#include "rgb_app.h"
#include "cdc_app.h"
#include "cfg_app.h"
#include "ai_app.h"

/*
 * Temporary ESP32-S3 devboard bring-up switch.
 * Set to 0 when the real SmartKB PCB peripherals are assembled.
 */
#define SMARTKB_DEVBOARD_MODE 0

/* ====================================================================
 * 本地常量 — 任务栈大小、优先级、队列容量。
 * ==================================================================== */

#define KEYBOARD_STACK    4096
#define DISPLAY_STACK     4096
#define POSE_STACK        4096
#define HID_STACK         4096
#define BUZZER_STACK      4096
#define WIFI_STACK        8192
#define STATS_STACK       4096
#define RGB_STACK         3072
#define CDC_STACK         6144
#define CFG_STACK         3072
#define AI_STACK          12288

#define KEYBOARD_PRIO     5
#define DISPLAY_PRIO      3
#define POSE_PRIO         4
#define HID_PRIO          6
#define BUZZER_PRIO       2
#define WIFI_PRIO         1
#define STATS_PRIO        3
#define RGB_PRIO          2
#define CDC_PRIO          5
#define CFG_PRIO          2
#define AI_PRIO           2

#define KBD_STATS_QSIZE   32
#define KBD_HID_QSIZE     32
#define KBD_DISPLAY_QSIZE 16
#define POSE_DISPLAY_QSIZE 16
#define WIFI_DISPLAY_QSIZE 8
#define BUZZER_COMMAND_QSIZE 8
#define RGB_COMMAND_QSIZE 8
#define CFG_COMMAND_QSIZE 4
#define AI_TRANSLATE_QSIZE 4

/* ====================================================================
 * 任务索引枚举（供队列配置中的 task_a / task_b 引用）
 * ==================================================================== */
enum {
    TASK_IDX_DISABLED = -1,
#if SMARTKB_DEVBOARD_MODE
    TASK_IDX_KEYBOARD = TASK_IDX_DISABLED,
    TASK_IDX_DISPLAY = TASK_IDX_DISABLED,
    TASK_IDX_POSE = TASK_IDX_DISABLED,
    TASK_IDX_HID = 0,
    TASK_IDX_BUZZER = TASK_IDX_DISABLED,
    TASK_IDX_WIFI = 1,
    TASK_IDX_STATS = TASK_IDX_DISABLED,
    TASK_IDX_RGB = TASK_IDX_DISABLED,
    TASK_IDX_CDC = 2,
    TASK_IDX_CFG = 3,
    TASK_IDX_AI = 4,
#else
    TASK_IDX_KEYBOARD = 0,
    TASK_IDX_DISPLAY,
#if SMARTKB_POSE_ENABLED
    TASK_IDX_POSE,
    TASK_IDX_HID,
    TASK_IDX_BUZZER,
    TASK_IDX_WIFI,
    TASK_IDX_STATS,
    TASK_IDX_RGB,
    TASK_IDX_CDC,
    TASK_IDX_CFG,
    TASK_IDX_AI,
#else
    TASK_IDX_POSE = TASK_IDX_DISABLED,
    TASK_IDX_HID = 2,
    TASK_IDX_BUZZER,
    TASK_IDX_WIFI,
    TASK_IDX_STATS,
    TASK_IDX_RGB,
    TASK_IDX_CDC,
    TASK_IDX_CFG,
    TASK_IDX_AI,
#endif
#endif
};

/* ====================================================================
 * 任务配置表
 * ==================================================================== */

stSchedTaskCfgTdf taskTable[] = {
#if !SMARTKB_DEVBOARD_MODE
    {
        .pcName      = "keyboard",
        .pfnTask     = task_keyboard,
        .pfnInit     = keyboard_init,
        .ulPeriodMs  = 50,
        .ulStackSize = KEYBOARD_STACK,
        .ucPriority  = KEYBOARD_PRIO,
    },
    {
        .pcName      = "display",
        .pfnTask     = task_display,
        .pfnInit     = display_init,
        .ulPeriodMs  = 100,
        .ulStackSize = DISPLAY_STACK,
        .ucPriority  = DISPLAY_PRIO,
    },
#if SMARTKB_POSE_ENABLED
    {
        .pcName      = "pose",
        .pfnTask     = task_pose,
        .pfnInit     = pose_init,
        .ulPeriodMs  = POSE_TASK_PERIOD_MS,
        .ulStackSize = POSE_STACK,
        .ucPriority  = POSE_PRIO,
    },
#endif
#endif
    {
        .pcName      = "hid",
        .pfnTask     = task_hid,
        .pfnInit     = hid_init,
        .ulPeriodMs  = 10,
        .ulStackSize = HID_STACK,
        .ucPriority  = HID_PRIO,
    },
#if !SMARTKB_DEVBOARD_MODE
    {
        .pcName      = "buzzer",
        .pfnTask     = task_buzzer,
        .pfnInit     = buzzer_init,
        .ulPeriodMs  = 50,
        .ulStackSize = BUZZER_STACK,
        .ucPriority  = BUZZER_PRIO,
    },
#endif
    {
        .pcName      = "wifi",
        .pfnTask     = task_wifi,
        .pfnInit     = wifi_init,
        .ulPeriodMs  = 200,
        .ulStackSize = WIFI_STACK,
        .ucPriority  = WIFI_PRIO,
    },
#if !SMARTKB_DEVBOARD_MODE
    {
        .pcName      = "stats",
        .pfnTask     = task_stats,
        .pfnInit     = stats_init,
        .ulPeriodMs  = 100,
        .ulStackSize = STATS_STACK,
        .ucPriority  = STATS_PRIO,
    },
    {
        .pcName      = "rgb",
        .pfnTask     = task_rgb,
        .pfnInit     = rgb_init,
        .ulPeriodMs  = RGB_TASK_TICK_MS,
        .ulStackSize = RGB_STACK,
        .ucPriority  = RGB_PRIO,
    },
#endif
    {
        .pcName      = "cdc",
        .pfnTask     = task_cdc,
        .pfnInit     = cdc_init,
        .ulPeriodMs  = 10,
        .ulStackSize = CDC_STACK,
        .ucPriority  = CDC_PRIO,
    },
    {
        .pcName      = "cfg",
        .pfnTask     = task_cfg,
        .pfnInit     = NULL,
        .ulPeriodMs  = 100,
        .ulStackSize = CFG_STACK,
        .ucPriority  = CFG_PRIO,
    },
    {
        .pcName      = "ai",
        .pfnTask     = task_ai,
        .pfnInit     = NULL,
        .ulPeriodMs  = 1000,
        .ulStackSize = AI_STACK,
        .ucPriority  = AI_PRIO,
    },
};

const uint8_t TASK_COUNT = sizeof(taskTable) / sizeof(stSchedTaskCfgTdf);

/* ====================================================================
 * 队列配置表
 *
 * 索引位置与 emSchedQueueIdTdf 枚举值一一对应。
 * task_a = 生产者索引，task_b = 消费者索引（见上方 TASK_IDX_* 枚举）。
 * ==================================================================== */

stSchedQueueCfgTdf queueTable[] = {
    [SchedQueueKbdStats] = {
        .ulItemSize = sizeof(keyboard_event_t),
        .ulMaxItems = KBD_STATS_QSIZE,
        .iTaskA     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_KEYBOARD,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_STATS,
    },
    [SchedQueueKbdHid] = {
        .ulItemSize = sizeof(keyboard_event_t),
        .ulMaxItems = KBD_HID_QSIZE,
        .iTaskA     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_KEYBOARD,
        .iTaskB     = TASK_IDX_HID,
    },
    [SchedQueueKbdDisplay] = {
        .ulItemSize = sizeof(keyboard_event_t),
        .ulMaxItems = KBD_DISPLAY_QSIZE,
        .iTaskA     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_KEYBOARD,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_DISPLAY,
    },
    [SchedQueuePoseDisplay] = {
        .ulItemSize = sizeof(pose_data_t),
        .ulMaxItems = POSE_DISPLAY_QSIZE,
        .iTaskA     = (SMARTKB_DEVBOARD_MODE || !SMARTKB_POSE_ENABLED) ? TASK_IDX_DISABLED : TASK_IDX_POSE,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_DISPLAY,
    },
    [SchedQueueWifiDisplay] = {
        .ulItemSize = sizeof(display_msg_t),
        .ulMaxItems = WIFI_DISPLAY_QSIZE,
        .iTaskA     = TASK_IDX_WIFI,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_DISPLAY,
    },
    [SchedQueueBuzzerCommand] = {
        .ulItemSize = sizeof(buzzer_command_t),
        .ulMaxItems = BUZZER_COMMAND_QSIZE,
        .iTaskA     = (SMARTKB_DEVBOARD_MODE || !SMARTKB_POSE_ENABLED) ? TASK_IDX_DISABLED : TASK_IDX_POSE,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_BUZZER,
    },
    [SchedQueueRgbCommand] = {
        .ulItemSize = sizeof(rgb_command_t),
        .ulMaxItems = RGB_COMMAND_QSIZE,
        .iTaskA     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_CDC : TASK_IDX_DISPLAY,
        .iTaskB     = SMARTKB_DEVBOARD_MODE ? TASK_IDX_DISABLED : TASK_IDX_RGB,
    },
    [SchedQueueCfgCommand] = {
        .ulItemSize = sizeof(cfg_command_t),
        .ulMaxItems = CFG_COMMAND_QSIZE,
        .iTaskA     = TASK_IDX_CDC,
        .iTaskB     = TASK_IDX_CFG,
    },
    [SchedQueueAiTranslate] = {
        .ulItemSize = sizeof(ai_request_t),
        .ulMaxItems = AI_TRANSLATE_QSIZE,
        .iTaskA     = TASK_IDX_CDC,
        .iTaskB     = TASK_IDX_AI,
    },
};

const uint8_t QUEUE_COUNT = sizeof(queueTable) / sizeof(stSchedQueueCfgTdf);
