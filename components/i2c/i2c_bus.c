#include "i2c_bus.h"

#include "config.h"
#include "esp_log.h"

static const char *TAG = "i2c_bus";

static i2c_master_bus_handle_t s_i2c0_bus;

esp_err_t i2c_bus_init(void)
{
    if (s_i2c0_bus != NULL) {
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C0_PORT,
        .scl_io_num = I2C0_SCL_PIN,
        .sda_io_num = I2C0_SDA_PIN,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    esp_err_t ret = i2c_new_master_bus(&bus_cfg, &s_i2c0_bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C0 bus create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "I2C0 initialized (SCL=%d, SDA=%d, %d Hz)",
             I2C0_SCL_PIN, I2C0_SDA_PIN, I2C0_CLK_SPEED);
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus_get_handle(void)
{
    return s_i2c0_bus;
}
