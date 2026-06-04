#ifndef SMARTKB_TASK_TABLE_H
#define SMARTKB_TASK_TABLE_H

#include "scheduler.h"

#ifdef __cplusplus
extern "C" {
#endif

extern stSchedTaskCfgTdf  taskTable[];
extern const uint8_t      TASK_COUNT;
extern stSchedQueueCfgTdf queueTable[];
extern const uint8_t      QUEUE_COUNT;

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_TASK_TABLE_H */
