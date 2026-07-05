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
 *   周期读取 MPU6050 → 算出 pitch/roll → 塞进 FreeRTOS 队列给 display 用。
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

static const char *TAG = "pose";

/* 弧度转度数：180 / π ≈ 57.2957795 */
#define POSE_RAD_TO_DEG  57.2957795f

static volatile bool s_warning_enabled = true;

void pose_app_set_warning_enabled(bool enabled)
{
    s_warning_enabled = enabled;
    ESP_LOGI(TAG, "pose warning %s", enabled ? "enabled" : "disabled");
}

bool pose_app_is_warning_enabled(void)
{
    return s_warning_enabled;
}

static uint16_t pose_cooldown_ticks(void)
{
    return (uint16_t)((POSE_WARNING_COOLDOWN_MS + POSE_TASK_PERIOD_MS - 1U) /
                      POSE_TASK_PERIOD_MS);
}

/**
 * @brief  判断姿态是否异常（倾斜超过配置阈值）
 *
 * @param pose  计算好的姿态角度
 * @return      true = 姿态超限；false = 正常
 */
static bool pose_is_abnormal(const pose_data_t *pose)
{
    if (pose == NULL) {
        return false;
    }

    return pose->tilt > POSE_WARNING_DEG;
}

/**
 * @brief  从 MPU6050 原始数据计算姿态角度
 *
 * 当前为 MVP 实现：纯加速度计方案，不用陀螺仪。
 *
 * Pitch（俯仰角）：
 *   atan2(-accel_x, sqrt(accel_y² + accel_z²)) * 180/π
 *
 * Roll（横滚角）：
 *   atan2(accel_y, accel_z) * 180/π
 *
 * Yaw（偏航角）：
 *   固定为 0.0f。MPU6050 没有磁力计，偏航角不可观测。
 *
 * @param raw   pose_read_all() 返回的原始 6 轴数据
 * @return      计算好的 pose_data_t（pitch/roll/yaw，单位为度）
 */
static pose_data_t pose_from_raw(const pose_raw_data_t *raw)
{
    int32_t accel_x = (int32_t)raw->accel_x * POSE_ACCEL_X_SIGN;
    int32_t accel_y = (int32_t)raw->accel_y * POSE_ACCEL_Y_SIGN;
    int32_t accel_z = (int32_t)raw->accel_z * POSE_ACCEL_Z_SIGN;
    float accel_len = sqrtf((float)accel_x * accel_x +
                            (float)accel_y * accel_y +
                            (float)accel_z * accel_z);
    float z_ratio = accel_len > 0.0f ? (float)accel_z / accel_len : 1.0f;

    if (z_ratio > 1.0f) {
        z_ratio = 1.0f;
    } else if (z_ratio < -1.0f) {
        z_ratio = -1.0f;
    }

    pose_data_t pose = {
        .pitch = atan2f((float)-accel_x,
                        sqrtf((float)accel_y * accel_y +
                              (float)accel_z * accel_z)) * POSE_RAD_TO_DEG,
        .roll = atan2f((float)accel_y, (float)accel_z) * POSE_RAD_TO_DEG,
        .yaw = 0.0f,
        .tilt = acosf(z_ratio) * POSE_RAD_TO_DEG,
    };

    return pose;
}

void task_pose(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    pose_raw_data_t raw;
    uint8_t read_fail_log_divider = 0;
    uint8_t abnormal_streak = 0;
    uint16_t buzzer_cooldown = 0;

    ESP_LOGI(TAG, "task running (accel sign x=%d y=%d z=%d)",
             POSE_ACCEL_X_SIGN, POSE_ACCEL_Y_SIGN, POSE_ACCEL_Z_SIGN);

    while (1) {
        esp_err_t ret = pose_read_all(&raw);
        if (ret == ESP_OK) {
            read_fail_log_divider = 0;

            pose_data_t pose = pose_from_raw(&raw);
            if (xQueueSend(ctx->qhPoseDisplay, &pose, 0) != pdPASS) {
                ESP_LOGD(TAG, "pose display queue full");
            }

            bool abnormal = pose_is_abnormal(&pose);
            if (abnormal) {
                if (abnormal_streak < POSE_WARNING_STREAK_COUNT) {
                    abnormal_streak++;
                }
            } else {
                abnormal_streak = 0;
            }

            if (buzzer_cooldown > 0) {
                buzzer_cooldown--;
            } else if (s_warning_enabled &&
                       abnormal &&
                       abnormal_streak >= POSE_WARNING_STREAK_COUNT) {
                buzzer_command_t cmd = buzzer_make_beep(POSE_WARNING_BEEP_MS);
                (void)buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
                buzzer_cooldown = pose_cooldown_ticks();
            }
        } else {
            abnormal_streak = 0;
            if (read_fail_log_divider == 0) {
                ESP_LOGW(TAG, "read failed: %s", esp_err_to_name(ret));
            }
            read_fail_log_divider = (uint8_t)((read_fail_log_divider + 1U) % 20U);
        }

        vTaskDelay(pdMS_TO_TICKS(POSE_TASK_PERIOD_MS));
    }
}
