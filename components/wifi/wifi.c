#include "wifi.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_netif.h"

static const char *TAG = "wifi";

void wifi_init(void)
{
    /* Create default station network interface. */
    esp_netif_create_default_wifi_sta();

    /* WiFi init config with default parameters. */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    ESP_LOGI(TAG, "initialized (WiFi STA mode)");
}

void task_wifi(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: connect to AP, maintain connection, MQTT publish */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
