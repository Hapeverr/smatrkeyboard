#include "wifi_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_netif.h"

static const char *TAG = "wifi";

void wifi_init(void)
{
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    ESP_LOGI(TAG, "initialized (WiFi STA mode)");
}
