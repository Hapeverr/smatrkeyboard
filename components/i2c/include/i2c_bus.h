#ifndef SMARTKB_I2C_BUS_H
#define SMARTKB_I2C_BUS_H

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t i2c_bus_init(void);
i2c_master_bus_handle_t i2c_bus_get_handle(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_I2C_BUS_H */
