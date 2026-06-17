#ifndef SMARTKB_RGB_APP_H
#define SMARTKB_RGB_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

void task_rgb(void *pvParameters);
bool rgb_send_command(QueueHandle_t qhRgbCommand,
                      const rgb_command_t *cmd,
                      TickType_t ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_RGB_APP_H */
