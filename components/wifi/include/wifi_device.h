#ifndef SMARTKB_WIFI_DEVICE_H
#define SMARTKB_WIFI_DEVICE_H

#include "config.h"
#include <stdbool.h>
#include "esp_wifi.h"
#include "esp_netif.h"

#ifdef __cplusplus
extern "C" {
#endif

void wifi_init(void);

typedef enum {
    WIFI_DEVICE_IDLE = 0,
    WIFI_DEVICE_CONNECTING,
    WIFI_DEVICE_RETRYING,
    WIFI_DEVICE_ONLINE,
    WIFI_DEVICE_FAILED,
} wifi_device_status_t;

typedef struct {
    wifi_device_status_t status;
    bool got_ip;
    uint8_t retry_count;
    esp_ip4_addr_t ip;
} wifi_device_state_t;

wifi_device_state_t wifi_get_state(void);
const char *wifi_get_status_text(wifi_device_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_WIFI_DEVICE_H */
