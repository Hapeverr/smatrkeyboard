#include "pose_app.h"

#include <math.h>

static const char *TAG = "pose";

#define POSE_TASK_PERIOD_MS 50
#define POSE_RAD_TO_DEG    57.2957795f

static pose_data_t pose_from_raw(const pose_raw_data_t *raw)
{
    pose_data_t pose = {
        .pitch = atan2f((float)-raw->accel_x,
                        sqrtf((float)raw->accel_y * raw->accel_y +
                              (float)raw->accel_z * raw->accel_z)) * POSE_RAD_TO_DEG,
        .roll = atan2f((float)raw->accel_y, (float)raw->accel_z) * POSE_RAD_TO_DEG,
        .yaw = 0.0f,
    };

    return pose;
}

void task_pose(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    pose_raw_data_t raw;

    ESP_LOGI(TAG, "task running");
    while (1) {
        esp_err_t ret = pose_read_all(&raw);
        if (ret == ESP_OK) {
            pose_data_t pose = pose_from_raw(&raw);
            if (xQueueSend(ctx->qhPoseDisplay, &pose, 0) != pdPASS) {
                ESP_LOGW(TAG, "pose display queue full");
            }
        } else {
            ESP_LOGW(TAG, "read failed: %s", esp_err_to_name(ret));
        }

        vTaskDelay(pdMS_TO_TICKS(POSE_TASK_PERIOD_MS));
    }
}
