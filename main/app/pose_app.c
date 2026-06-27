/**
 * @file    pose_app.c
 * @brief   姿态传感器应用层任务
 * @author  hapever
 * @date    2026-06-16
 *
 * ============================================================================
 * 本任务做的事（一句话版）
 * ============================================================================
 *
 *   每 50ms 读一次 MPU6050 → 算出 pitch/roll → 塞进 FreeRTOS 队列给 display 用。
 *
 * ============================================================================
 * 任务循环（展开版）
 * ============================================================================
 *
 *   while (1) {
 *       ① pose_read_all(&raw)         → 读 MPU6050 6 轴原始数据
 *       ② pose_from_raw(&raw)         → 用 atan2f 算出 pitch/roll（度）
 *       ③ xQueueSend(qhPoseDisplay)   → 发给 display 任务
 *       ④ 异常检测 → buzzer_send_cmd  → 倾斜超 30° 触发蜂鸣器（带 3s 冷却）
 *       ⑤ vTaskDelay(50ms)            → 等 50ms，下一轮
 *   }
 *
 * ============================================================================
 * 分层边界
 * ============================================================================
 *
 *   本文件（app 层）负责：
 *     - FreeRTOS 任务循环（while(1) + vTaskDelay）
 *     - 队列发送（xQueueSend）
 *     - 角度计算（atan2f → pitch/roll）
 *
 *   本文件不负责：
 *     - 直接操作 MPU6050 寄存器 → 交给 pose_device.c
 *     - 创建队列                → 交给 scheduler.c
 *     - 在 OLED 上显示角度       → 交给 display_app.c
 *     - 蜂鸣器实际发声           → 交给 buzzer_app.c（本文件只发命令）
 */

#include "pose_app.h"
#include "buzzer_app.h"

#include <math.h>    /* atan2f, sqrtf */

/* ---- 日志标签，串口输出显示 "[pose]" ---- */
static const char *TAG = "pose";

/* ---- 任务周期（毫秒），即每秒读 20 次 ---- */
#define POSE_TASK_PERIOD_MS 50

/* ---- 弧度转度数：180 / π ≈ 57.2957795 ---- */
#define POSE_RAD_TO_DEG    57.2957795f

/* ---- 姿态异常阈值：绝对值超过此度数即告警 ---- */
#define POSE_WARNING_DEG   30.0f

/**
 * @brief  判断姿态是否异常（倾斜超过 30 度）
 *
 * @param pose  计算好的姿态角度
 * @return      true = 歪太厉害了，告警；false = 正常
 */
static bool pose_is_abnormal(const pose_data_t *pose)
{
    if (pose == NULL) {
        return false;
    }

    return pose->pitch > POSE_WARNING_DEG ||
           pose->pitch < -POSE_WARNING_DEG ||
           pose->roll > POSE_WARNING_DEG ||
           pose->roll < -POSE_WARNING_DEG;
}

/**
 * @brief  从 MPU6050 原始数据计算姿态角度
 *
 * 当前为 MVP 实现：纯加速度计方案，不用陀螺仪。
 *
 * Pitch（俯仰角）：
 *   atan2(-accel_x, sqrt(accel_y² + accel_z²)) * 180/π
 *   - 原理：X 轴加速度分量在 YZ 平面上的投影角度
 *   - 负号：因为加速度计静止时测到的是重力反方向
 *
 * Roll（横滚角）：
 *   atan2(accel_y, accel_z) * 180/π
 *   - 原理：Y 轴和 Z 轴加速度分量的反正切
 *
 * Yaw（偏航角）：
 *   固定为 0.0f
 *   - 原因：MPU6050 只有加速度计和陀螺仪，没有磁力计
 *   - 加速度计只能感知重力方向（俯仰/横滚），无法感知水平旋转
 *
 * @param raw   pose_read_all() 返回的原始 6 轴数据
 * @return      计算好的 pose_data_t（pitch/roll/yaw，单位为度）
 */
static pose_data_t pose_from_raw(const pose_raw_data_t *raw)
{
    pose_data_t pose = {
        /*
         * C99 指定初始化器：.字段名 = 值。
         * 只初始化列出的字段，其余字段自动填 0。
         *
         * atan2f(y, x)：返回 y/x 的反正切（弧度），返回值范围 [-π, π]。
         * 比 atanf 好在哪里？atan2f 能正确处理 x=0 和象限判断，
         * 而 atanf(y/x) 在 x=0 时直接除零。
         */
        .pitch = atan2f((float)-raw->accel_x,
                        sqrtf((float)raw->accel_y * raw->accel_y +
                              (float)raw->accel_z * raw->accel_z)) * POSE_RAD_TO_DEG,
        .roll = atan2f((float)raw->accel_y, (float)raw->accel_z) * POSE_RAD_TO_DEG,
        .yaw = 0.0f,    /* 没有磁力计，偏航角不可观测 */
    };

    return pose;
}

/**
 * @brief  姿态传感器 FreeRTOS 任务入口
 *
 * 由 scheduler 的 xTaskCreate() 创建，传入参数是 stSchedCtxTdf*，
 * 里面包含了所有队列句柄（本任务用到 qhPoseDisplay 和 qhBuzzerCommand）。
 *
 * 调度配置（在 task_table.c 中）：
 *   - 栈大小：4096 字节
 *   - 优先级：4（中等，低于键盘 5/HID 6，高于显示 3）
 *   - 周期：50ms
 *
 * @param pvParameters  实际类型是 stSchedCtxTdf*，指向队列句柄集合
 */
void task_pose(void *pvParameters)
{
    /*
     * pvParameters 是 xTaskCreate 的第 4 个参数，
     * scheduler.c 传入的是 &s_stCtx（队列句柄篮子）。
     * 这里把 void* 转回真正的类型。
     */
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    pose_raw_data_t raw;      /* 栈上分配，每轮循环复用 */
    uint8_t read_fail_log_divider = 0;

    /* 蜂鸣器冷却计数器：发完命令后倒计数，避免每 50ms 重复触发
     * 60 轮 × 50ms = 3000ms = 3 秒冷却 */
    static uint8_t buzzer_cooldown = 0;

    ESP_LOGI(TAG, "task running");

    while (1) {
        /* ---- ① 读 MPU6050 原始数据 ---- */
        esp_err_t ret = pose_read_all(&raw);
        if (ret == ESP_OK) {
            read_fail_log_divider = 0;

            /* ---- ② 计算角度 ---- */
            pose_data_t pose = pose_from_raw(&raw);

            /* ---- ③ 发送到 display 队列 ----
             *
             * xQueueSend(队列句柄, 数据指针, 超时毫秒)
             *   超时 = 0 → 队列满了立刻返回 pdFALSE，不等。
             *
             * 为什么选择非阻塞？
             *   姿态数据每 50ms 产出一条，如果 display 来不及消费，
             *   队列最终会满。阻塞等待会让 pose 任务卡住，
             *   错过下一帧传感器数据。丢弃旧数据、继续采集新数据
             *   比卡住等 display 更重要。
             */
            if (xQueueSend(ctx->qhPoseDisplay, &pose, 0) != pdPASS)
            {
                ESP_LOGW(TAG, "pose display queue full");
            }

            /* ---- ④ 姿态异常 → 蜂鸣器告警 ----
             *
             * buzzer_cooldown 是冷却计数器，只在冷却归零时才发新命令。
             * 避免每 50ms 重复触发，给蜂鸣器足够的执行时间。
             *
             * buzzer_make_beep(500)：1000Hz + 50% 音量 + 500ms 单次"嘀"声。
             * 冷却 = 60 轮 × 50ms = 3000ms，留给 task_buzzer 充分执行完毕。
             */
            if (buzzer_cooldown > 0) {
                buzzer_cooldown--;
            } else if (pose_is_abnormal(&pose)) {
                buzzer_command_t cmd = buzzer_make_beep(500);
                (void)buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
                buzzer_cooldown = 60;
            }
        } 
        else 
        {
            /* ---- ④ 读失败：打日志，继续下一轮 ---- */
            if (read_fail_log_divider == 0) {
                ESP_LOGW(TAG, "read failed: %s", esp_err_to_name(ret));
            }
            read_fail_log_divider = (uint8_t)((read_fail_log_divider + 1U) % 20U);
        }

        /*
         * ---- ⑤ 等 50ms ----
         *
         * vTaskDelay 会让出 CPU 给其他任务（display、keyboard、HID…）。
         * FreeRTOS 是抢占式调度：50ms 到了之后，
         * 如果有更高优先级任务在跑（如 HID 优先级 6），
         * 会先让高优先级跑完再回来。
         *
         * pdMS_TO_TICKS(50) 把毫秒转成 FreeRTOS 滴答数。
         * 默认 tick 频率 100Hz → 1 tick = 10ms → 50ms = 5 ticks。
         */
        vTaskDelay(pdMS_TO_TICKS(POSE_TASK_PERIOD_MS));
    }
}
