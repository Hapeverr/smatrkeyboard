#include "wifi_app.h"

static const char *TAG = "wifi";

static void wifi_publish_status(QueueHandle_t qhWifiDisplay,
                                const char *status_text)
{
    if (qhWifiDisplay == NULL || status_text == NULL) {
        return;
    }

    display_msg_t msg = {0};
    snprintf(msg.text, sizeof(msg.text), "%s", status_text);
    (void)xQueueSend(qhWifiDisplay, &msg, 0);
}

void task_wifi(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    wifi_device_status_t last_status = WIFI_DEVICE_IDLE;
    wifi_publish_status(ctx->qhWifiDisplay,
                        wifi_get_status_text(WIFI_DEVICE_CONNECTING));

    while (1) {
        wifi_device_state_t state = wifi_get_state();

        if (state.status != last_status) {
            const char *status_text = wifi_get_status_text(state.status);
            wifi_publish_status(ctx->qhWifiDisplay, status_text);
            ESP_LOGI(TAG, "%s", status_text);
            last_status = state.status;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
