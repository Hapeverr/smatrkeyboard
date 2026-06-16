#include "pose_device.h"
#include "i2c_bus.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "pose";

void pose_init(void)
{
    i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();
    ESP_ERROR_CHECK(bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE);

    ESP_ERROR_CHECK(i2c_master_probe(bus_handle, MPU6050_I2C_ADDR,
                                     I2C0_TIMEOUT_MS));
    ESP_LOGI(TAG, "initialized (I2C0, MPU6050 @ 0x%02X found)", MPU6050_I2C_ADDR);
}
