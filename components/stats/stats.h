#ifndef SMARTKB_STATS_H
#define SMARTKB_STATS_H

#include "config.h"
#include "nvs.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the NVS partition for statistics persistence.
 *
 * Opens the NVS partition defined by NVS_PARTITION_NAME and stores
 * the handle for the stats task.
 */
void stats_init(void);

/**
 * @brief FreeRTOS task — dequeues keyboard_event_t from
 *        keyboard→stats queue, computes WPM / key counts, and
 *        persists summary data to NVS.
 */
void task_stats(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_STATS_H */
