#include "pose.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "pose";

void pose_init(void)
{
    /* Create I2C master bus (same pins as display — shared bus).
     * NOTE: In production, receive the bus handle from main.c instead
     * of creating a second handle on the same pins. */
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

    /* Probe for MPU6050 (timeout is int, not TickType_t). */
    ESP_ERROR_CHECK(i2c_master_probe(bus_handle, MPU6050_I2C_ADDR,
                                     I2C0_TIMEOUT_MS));
    ESP_LOGI(TAG, "initialized (I2C0, MPU6050 @ 0x%02X found)", MPU6050_I2C_ADDR);
}

void task_pose(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: read MPU6050 registers, compute angles, post to queue */
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
