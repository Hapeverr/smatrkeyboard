#include "display_app.h"

static const char *TAG = "display";

void task_display(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    uint32_t tick = 0;
    pose_data_t pose = {0};
    bool pose_valid = false;

    ESP_ERROR_CHECK(display_printf(0, "SmartKB"));
    ESP_ERROR_CHECK(display_printf(1, "MPU6050"));
    ESP_ERROR_CHECK(display_printf(2, "P: --.-"));
    ESP_ERROR_CHECK(display_printf(3, "R: --.-"));
    ESP_ERROR_CHECK(display_printf(4, "Y:  0.0"));

    while (1) {
        while (xQueueReceive(ctx->qhPoseDisplay, &pose, 0) == pdPASS) {
            pose_valid = true;
        }

        if (pose_valid) {
            ESP_ERROR_CHECK(display_printf(2, "P:%5.1f", (double)pose.pitch));
            ESP_ERROR_CHECK(display_printf(3, "R:%5.1f", (double)pose.roll));
            ESP_ERROR_CHECK(display_printf(4, "Y:%5.1f", (double)pose.yaw));
        }

        ESP_ERROR_CHECK(display_printf(7, "C:%05lu", (unsigned long)tick++));
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
