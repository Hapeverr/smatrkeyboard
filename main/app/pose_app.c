#include "pose_app.h"
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

static const char *TAG = "pose";

void task_pose(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    (void)ctx;
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: read MPU6050 registers, compute angles, post to queue
         * ctx->qhPoseDisplay */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
