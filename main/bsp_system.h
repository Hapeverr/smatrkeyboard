#ifndef SMARTKB_BSP_SYSTEM_H
#define SMARTKB_BSP_SYSTEM_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "scheduler.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "keyboard_device.h"
#include "display_device.h"
#include "pose_device.h"
#include "hid_device.h"
#include "buzzer_device.h"
#include "wifi_device.h"
#include "stats_device.h"
#include "rgb_device.h"
#include "cdc_device.h"

/*
 * App-layer convenience header, modeled after the STM32 bsp_system.h pattern.
 * App headers include this file; this file intentionally does not include
 * *_app.h headers, so app modules keep communicating through FreeRTOS queues
 * rather than direct task-to-task calls.
 */

#endif /* SMARTKB_BSP_SYSTEM_H */
