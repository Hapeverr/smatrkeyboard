#ifndef SMARTKB_DISPLAY_H
#define SMARTKB_DISPLAY_H

#include "config.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the SSD1306 OLED on I2C0 at address 0x3C.
 *
 * Creates the I2C master bus (pins / speed from config.h), probes for
 * the OLED, and stores the device handle for later use.
 */
void display_init(void);

/**
 * @brief FreeRTOS task — receives keyboard_event_t, pose_data_t, and
 *        display_msg_t from queues and updates the OLED screen.
 */
void task_display(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_DISPLAY_H */
