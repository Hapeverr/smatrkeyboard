#include "stats_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"

static const char *TAG = "stats";

void stats_init(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_PARTITION_NAME, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        nvs_close(nvs_handle);
    }
    ESP_LOGI(TAG, "initialized (NVS partition: \"%s\")", NVS_PARTITION_NAME);
}
