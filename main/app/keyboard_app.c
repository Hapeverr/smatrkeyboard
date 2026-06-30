/**
 * @file    keyboard_app.c
 * @brief   键盘 App 任务 —— 搬运工
 *
 * 角色：设备层（扫硬件）和 HID 任务之间的桥梁。
 * 不关心键码、USB、修饰键——只负责把扫描到的按键事件原样投递到队列。
 *
 * 数据流（每 5ms 一轮）：
 *   keyboard_scan() → keyboard_get_events() → xQueueSend(qhKeyboardHid)
 *
 * 5ms 扫描间隔 > 2ms 机械抖动 = 自带消抖，不需要逐键计数器。
 */

#include "keyboard_app.h"   /* 自己的头 include bsp_system.h → 带进所有依赖 */

static const char *TAG = "keyboard";   /* ESP_LOGx 日志标签，输出前缀 "keyboard:" */

static void keyboard_publish_event(QueueHandle_t queue,
                                   const keyboard_event_t *event)
{
    if (queue == NULL || event == NULL) {
        return;
    }

    (void)xQueueSend(queue, event, 0);
}

static TickType_t keyboard_scan_delay_ticks(void)
{
    TickType_t ticks = pdMS_TO_TICKS(KEYBOARD_SCAN_MS);
    return ticks > 0 ? ticks : 1;
}

/**
 * @brief FreeRTOS 键盘扫描任务入口
 *
 * scheduler 在 vSchedStart() 阶段通过 xTaskCreate 启动。
 * pvParameters → &s_stCtx（全局上下文，包含所有队列句柄）
 */
void task_keyboard(void *pvParameters)
{
    /* 还原上下文指针：(void *) → (stSchedCtxTdf *) 是编译期类型检查，无机器码 */
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");   /* 启动日志，确认任务跑起来了 */

    /* 事件缓冲区：16 个够用，5ms 间隔人手不可能同时触发太多键 */
    keyboard_event_t events[16];

    while (1) {
        /* ---- 第 1 步：扫一轮全矩阵（纯硬件操作，不感知 FreeRTOS） ---- */
        keyboard_scan();

        /* ---- 第 2 步：取出本轮检出的事件 ---- */
        /* sizeof(events)/sizeof(events[0]) = 48/3 = 16，自动算数组长度 */
        uint8_t event_count = keyboard_get_events(events,
                                                   sizeof(events) / sizeof(events[0]));

        /* ---- 第 3 步：逐个投递到 HID 队列 ---- */
        for (uint8_t i = 0; i < event_count; i++) {
            /* 调试日志：Proteus 仿真时队友在 Virtual Terminal 上看 UART0 输出 */
            ESP_LOGI(TAG, "[scan] row=%u col=%u → %s",
                     events[i].row, events[i].col,
                     events[i].pressed ? "DOWN" : "UP");

            /* Non-blocking fan-out: HID is the main path, stats/display are
             * best-effort side channels and must never stall scanning. */
            keyboard_publish_event(ctx->qhKeyboardHid, &events[i]);
            keyboard_publish_event(ctx->qhKeyboardStats, &events[i]);
            keyboard_publish_event(ctx->qhKeyboardDisplay, &events[i]);
        }

        /* ---- 第 4 步：睡一个扫描周期，等按键抖动过去再扫下一轮 ---- */
        /* pdMS_TO_TICKS()：把毫秒转成 FreeRTOS tick 数 */
        vTaskDelay(keyboard_scan_delay_ticks());
    }
}
