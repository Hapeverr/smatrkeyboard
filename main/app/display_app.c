/**
 * @file    display_app.c
 * @brief   OLED 显示应用层任务
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 本任务做的事
 * ============================================================================
 *
 * 每 200ms 刷新一次 OLED 屏幕，显示内容：
 *
 *   第 0 行：SmartKB          （固定标题）
 *   第 1 行：MPU6050          （固定标题）
 *   第 2 行：P: 12.3          （俯仰角，来自 MPU6050）
 *   第 3 行：R: -5.7          （横滚角，来自 MPU6050）
 *   第 4 行：Y:  0.0          （偏航角，来自 MPU6050，固定为 0）
 *   第 7 行：C:00123          （帧计数器，用于确认屏幕在刷新）
 *
 * ============================================================================
 * 队列消费策略："排空 + 保留最新"
 * ============================================================================
 *
 * pose 任务每 50ms 发一条姿态数据，display 任务每 200ms 刷新一次。
 * 这意味着每次刷新时队列里已经积压了 ~4 条数据。
 *
 * 如果一条条渲染，用户看到的是 200ms 前的旧数据。
 * 所以用 while 循环一口气排空队列，只保留最后一条：
 *
 *   while (xQueueReceive(ctx->qhPoseDisplay, &pose, 0) == pdPASS) {
 *       pose_valid = true;   // 每收到一条就覆盖，循环结束后保留最后一条
 *   }
 *
 * 这保证了 OLED 上显示的永远是最新的姿态数据。
 *
 * ============================================================================
 * 屏幕物理约束
 * ============================================================================
 *
 * OLED 竖屏安装（portrait 模式），逻辑坐标 64×128：
 *   - 每行最多 8 个字符（8×16 字体缩放后）
 *   - 共 8 行（行号 0-7）
 *   - 显示字符串超过 8 字符会被截断
 */

#include "display_app.h"

/* ---- 日志标签，串口输出显示 "[display]" ---- */
static const char *TAG = "display";

/**
 * @brief  OLED 显示 FreeRTOS 任务入口
 *
 * 调度配置（在 task_table.c 中）：
 *   - 栈大小：4096 字节
 *   - 优先级：3（低于 pose 的 4，低于 keyboard 的 5）
 *   - 周期：200ms
 *
 * 初始化时画静态行（标题和占位符），
 * 之后每 200ms 刷新动态行（姿态数据 + 帧计数）。
 *
 * @param pvParameters  实际类型是 stSchedCtxTdf*，指向队列句柄集合
 */
void task_display(void *pvParameters)
{
    /*
     * pvParameters 是 xTaskCreate 的第 4 个参数，
     * scheduler.c 传入的是 &s_stCtx（所有队列句柄都在里面）。
     */
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    /* ---- 帧计数器：每刷新一次 +1，用来确认屏幕没卡死 ---- */
    uint32_t tick = 0;

    /* ---- 姿态数据缓存 + 有效标志 ---- */
    pose_data_t pose = {0};       /* 初始化为全 0 */
    bool pose_valid = false;      /* 还没收到过真实数据 */
    display_msg_t wifi_msg = {0};
    bool wifi_valid = false;

    /* ---- 画静态行（只在启动时执行一次）---- */
    ESP_ERROR_CHECK(display_printf(0, "SmartKB"));     /* 第 0 行：项目名          */
    ESP_ERROR_CHECK(display_printf(1, "MPU6050"));     /* 第 1 行：传感器型号        */
    ESP_ERROR_CHECK(display_printf(2, "P: --.-"));     /* 第 2 行：pitch 占位       */
    ESP_ERROR_CHECK(display_printf(3, "R: --.-"));     /* 第 3 行：roll  占位       */
    ESP_ERROR_CHECK(display_printf(4, "Y:  0.0"));     /* 第 4 行：yaw   占位       */
    ESP_ERROR_CHECK(display_printf(5, "WiFi:--"));

    while (1) {
        /* ================================================================
         * ① 队列排空：一口气读完所有积压的姿态数据，只保留最后一条
         *
         * xQueueReceive(队列, 接收缓冲区, 超时)
         *   超时 = 0 → 非阻塞接收。
         *     队列为空 → 返回 pdFALSE，立刻退出 while
         *     队列有数据 → 返回 pdPASS，把数据拷到 &pose，继续循环
         *
         * 循环结束后 pose 里存的就是最新一条。
         * ================================================================ */
        while (xQueueReceive(ctx->qhPoseDisplay, &pose, 0) == pdPASS) {
            pose_valid = true;   /* 标记"收到过数据"，每收到一条就覆盖 pose */
        }

        while (xQueueReceive(ctx->qhWifiDisplay, &wifi_msg, 0) == pdPASS) {
            wifi_valid = true;
        }

        /* ---- ② 只有收到过数据才刷新姿态行 ---- */
        if (pose_valid) {
            /*
             * display_printf(行号, 格式化字符串, ...)
             *   内部是 vsnprintf → display_print_line，自动截断。
             *
             * "%5.1f" 格式：浮点数，占 5 位宽度，1 位小数。
             *   例如：12.3 → " 12.3"
             *        -5.7 → " -5.7"
             *
             * (double) 强制转换：printf 族函数的 %f 需要 double，
             *   float 会自动提升，但显式写出来更清晰。
             */
            ESP_ERROR_CHECK(display_printf(2, "P:%5.1f", (double)pose.pitch));
            ESP_ERROR_CHECK(display_printf(3, "R:%5.1f", (double)pose.roll));
            ESP_ERROR_CHECK(display_printf(4, "Y:%5.1f", (double)pose.yaw));
        }

        if (wifi_valid) {
            ESP_ERROR_CHECK(display_printf(5, "%s", wifi_msg.text));
        }

        /* ---- ③ 帧计数器：证明任务还在跑 ---- */
        ESP_ERROR_CHECK(display_printf(7, "C:%05lu", (unsigned long)tick++));

        /*
         * ---- ④ 等 200ms ----
         *
         * 200ms = 5Hz 刷新率。OLED 不需要高刷，同时给其他任务
         * （键盘、HID、pose）留出足够的 CPU 时间。
         */
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
