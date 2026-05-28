#ifndef SMARTKB_KEYBOARD_H
#define SMARTKB_KEYBOARD_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the keyboard GPIO matrix scanner.
 *
 * Configures ROW pins as outputs (driven low) and COL pins as inputs
 * with internal pull-ups.  Called once from app_main().
 */
void keyboard_init(void);

/**
 * @brief FreeRTOS task — scans the NxM matrix, debounces, and posts
 *        keyboard_event_t items to the keyboard→stats, keyboard→hid,
 *        and keyboard→display queues.
 */
void task_keyboard(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_KEYBOARD_H */
