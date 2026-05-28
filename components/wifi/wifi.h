#ifndef SMARTKB_WIFI_H
#define SMARTKB_WIFI_H

#include "config.h"
#include "esp_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the WiFi station.
 *
 * Creates the default station netif, initialises the WiFi driver with
 * default config, and sets station mode.  Actual connection (SSID scan
 * + connect) happens in the task stub.
 */
void wifi_init(void);

/**
 * @brief FreeRTOS task — manages WiFi connection state and,
 *        eventually, MQTT publish; posts status strings to the
 *        wifi→display queue.
 */
void task_wifi(void *pvParameters);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_WIFI_H */
