#include "display_device.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "display";

void display_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .clk_source    = I2C_CLK_SRC_DEFAULT,
        .i2c_port      = I2C0_PORT,
        .scl_io_num    = I2C0_SCL_PIN,
        .sda_io_num    = I2C0_SDA_PIN,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus_handle = NULL;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));

    ESP_ERROR_CHECK(i2c_master_probe(bus_handle, OLED_I2C_ADDR,
                                     I2C0_TIMEOUT_MS));
    ESP_LOGI(TAG, "initialized (I2C0, OLED @ 0x%02X found)", OLED_I2C_ADDR);
}
