#include "buzzer_app.h"
#include <inttypes.h>

static const char *TAG = "buzzer";

bool buzzer_send_command(QueueHandle_t qhBuzzerCommand,
                         const buzzer_command_t *cmd,
                         TickType_t ticks_to_wait)
{
    if (qhBuzzerCommand == NULL || cmd == NULL) {
        return false;
    }

    return xQueueSend(qhBuzzerCommand, cmd, ticks_to_wait) == pdPASS;
}

void task_buzzer(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    buzzer_command_t cmd;

    while (1) {
        if (ctx->qhBuzzerCommand == NULL) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        if (xQueueReceive(ctx->qhBuzzerCommand, &cmd, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        if (cmd.duration_ms == 0 || cmd.duty_percent == 0 || cmd.freq_hz == 0) {
            (void)buzzer_stop();
            continue;
        }

        ESP_LOGI(TAG, "beep %"PRIu32" Hz for %"PRIu32" ms",
                 cmd.freq_hz, cmd.duration_ms);

        if (buzzer_start(cmd.freq_hz, cmd.duty_percent) == ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(cmd.duration_ms));
            (void)buzzer_stop();
        }
    }
}
