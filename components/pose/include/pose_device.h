#ifndef SMARTKB_POSE_DEVICE_H
#define SMARTKB_POSE_DEVICE_H

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int16_t accel_x;
    int16_t accel_y;
    int16_t accel_z;
    int16_t gyro_x;
    int16_t gyro_y;
    int16_t gyro_z;
} pose_raw_data_t;

void pose_init(void);
esp_err_t pose_read_all(pose_raw_data_t *raw);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_POSE_DEVICE_H */
