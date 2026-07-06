#ifndef SMARTKB_POSE_APP_H
#define SMARTKB_POSE_APP_H

#include "bsp_system.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void task_pose(void *pvParameters);
void pose_app_set_warning_enabled(bool enabled);
bool pose_app_is_warning_enabled(void);
void pose_app_set_warning_deg(float deg);   /* 可调倾斜阈值（5~60°），带 NVS 持久化 */
float pose_app_get_warning_deg(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_POSE_APP_H */
