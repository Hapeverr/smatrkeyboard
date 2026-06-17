#ifndef SMARTKB_WIFI_APP_H
#define SMARTKB_WIFI_APP_H

#include "bsp_system.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief WiFi 状态监控后台任务
 *
 * 每隔 500ms 轮询 wifi_get_state()，当状态发生变化时：
 * - 将状态文本（如 "WiFi:OK"）推送到 qhWifiDisplay 队列给 OLED 显示
 * - 通过 ESP_LOGI 打印日志
 *
 * WiFi 连接本身是自动的（由 device 层事件回调驱动），
 * 此任务只负责"观察 + 报告"，不主动操作 WiFi。
 *
 * @param pvParameters scheduler 传入的 stSchedCtxTdf 上下文
 */
void task_wifi(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_WIFI_APP_H */
