#include "pose_device.h"

#include "config.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "i2c_bus.h"
#include <stddef.h>

static const char *TAG = "pose";

#define MPU6050_REG_ACCEL_XOUT_H 0x3B
#define MPU6050_REG_PWR_MGMT_1   0x6B
#define MPU6050_REG_GYRO_CONFIG  0x1B
#define MPU6050_REG_ACCEL_CONFIG 0x1C

#define MPU6050_PWR_WAKE         0x00
#define MPU6050_GYRO_FS_250DPS   0x00
#define MPU6050_ACCEL_FS_2G      0x00
#define MPU6050_RAW_FRAME_BYTES  14

static i2c_master_dev_handle_t s_mpu6050_dev;

static int16_t read_be_i16(const uint8_t *buf)
{
    return (int16_t)((uint16_t)buf[0] << 8 | buf[1]);
}

static esp_err_t pose_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t tx_buf[] = {reg, value};
    return i2c_master_transmit(s_mpu6050_dev, tx_buf, sizeof(tx_buf),
                               I2C0_TIMEOUT_MS);
}

static esp_err_t pose_read_regs(uint8_t start_reg, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(s_mpu6050_dev, &start_reg, 1,
                                       data, len, I2C0_TIMEOUT_MS);
}

void pose_init(void)
{
    i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();
    ESP_ERROR_CHECK(bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE);

    if (s_mpu6050_dev == NULL) {
        i2c_device_config_t dev_cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = MPU6050_I2C_ADDR,
            .scl_speed_hz = I2C0_CLK_SPEED,
        };
        ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg,
                                                  &s_mpu6050_dev));
    }

    ESP_ERROR_CHECK(pose_write_reg(MPU6050_REG_PWR_MGMT_1, MPU6050_PWR_WAKE));
    ESP_ERROR_CHECK(pose_write_reg(MPU6050_REG_ACCEL_CONFIG, MPU6050_ACCEL_FS_2G));
    ESP_ERROR_CHECK(pose_write_reg(MPU6050_REG_GYRO_CONFIG, MPU6050_GYRO_FS_250DPS));

    ESP_LOGI(TAG, "initialized (MPU6050 @ 0x%02X, +/-2g, +/-250dps)",
             MPU6050_I2C_ADDR);
}

esp_err_t pose_read_all(pose_raw_data_t *raw)
{
    if (raw == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_mpu6050_dev == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t buf[MPU6050_RAW_FRAME_BYTES];
    esp_err_t ret = pose_read_regs(MPU6050_REG_ACCEL_XOUT_H, buf, sizeof(buf));
    if (ret != ESP_OK) {
        return ret;
    }

    raw->accel_x = read_be_i16(&buf[0]);
    raw->accel_y = read_be_i16(&buf[2]);
    raw->accel_z = read_be_i16(&buf[4]);
    raw->gyro_x = read_be_i16(&buf[8]);
    raw->gyro_y = read_be_i16(&buf[10]);
    raw->gyro_z = read_be_i16(&buf[12]);

    return ESP_OK;
}
