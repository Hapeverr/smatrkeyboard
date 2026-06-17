#ifndef SMARTKB_BUZZER_APP_H
#define SMARTKB_BUZZER_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

void task_buzzer(void *pvParameters);
bool buzzer_send_command(QueueHandle_t qhBuzzerCommand,
                         const buzzer_command_t *cmd,
                         TickType_t ticks_to_wait);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_BUZZER_APP_H */
