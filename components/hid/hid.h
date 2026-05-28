#ifndef SMARTKB_HID_H
#define SMARTKB_HID_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the USB HID subsystem.
 *
 * Depends on TinyUSB (tusb_init() once CONFIG_TINYUSB_ENABLED is set
 * in menuconfig).  Actual USB enumeration is out of scope for the
 * skeleton; this stub prints a reminder.
 */
void hid_init(void);

/**
 * @brief FreeRTOS task — dequeues keyboard_event_t from
 *        keyboard→hid queue and sends HID reports to the host.
 */
void task_hid(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_HID_H */
