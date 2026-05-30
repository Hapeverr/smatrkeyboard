#include "pose_app.h"
#include "esp_log.h"

static const char *TAG = "pose";

void task_pose(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: read MPU6050 registers, compute angles, post to queue */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
