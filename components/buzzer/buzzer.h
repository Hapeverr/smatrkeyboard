#ifndef SMARTKB_BUZZER_H
#define SMARTKB_BUZZER_H

#include "config.h"
#include "driver/ledc.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the buzzer LEDC PWM channel.
 *
 * Sets up the LEDC timer and channel per config.h parameters.
 */
void buzzer_init(void);

/**
 * @brief FreeRTOS task — generates PWM-driven tones via LEDC in
 *        response to events (key clicks, system alerts, etc.).
 */
void task_buzzer(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_BUZZER_H */
