#include "wifi_app.h"
#include "cdc_device.h"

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

static void wifi_publish_cdc_status(const char *status_text)
{
    if (status_text == NULL) {
        return;
    }

    char line[24];
    snprintf(line, sizeof(line), "STATE:%s\n", status_text);
    cdc_write_string(line);
}

void task_wifi(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    wifi_device_status_t last_status = WIFI_DEVICE_IDLE;
    int tick = 0;
    const char *initial_status = wifi_get_status_text(WIFI_DEVICE_CONNECTING);
    wifi_publish_status(ctx->qhWifiDisplay, initial_status);
    wifi_publish_cdc_status(initial_status);

    while (1) {
        wifi_device_state_t state = wifi_get_state();

        tick++;
        if (state.status != last_status || tick >= 20) {
            const char *status_text = wifi_get_status_text(state.status);
            wifi_publish_status(ctx->qhWifiDisplay, status_text);
            wifi_publish_cdc_status(status_text);
            ESP_LOGI(TAG, "%s", status_text);
            last_status = state.status;
            tick = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
