#ifndef SMARTKB_POSE_H
#define SMARTKB_POSE_H

#include "config.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the MPU6050 IMU on I2C0 at address 0x68.
 *
 * NOTE: I2C0 bus is shared with the display (OLED).  In production
 * this function should receive the already-created bus handle rather
 * than creating its own.
 */
void pose_init(void);

/**
 * @brief FreeRTOS task — samples MPU6050, computes pitch/roll/yaw,
 *        and posts pose_data_t to the pose→display queue.
 */
void task_pose(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_POSE_H */
