#ifndef SMARTKB_STATS_DEVICE_H
#define SMARTKB_STATS_DEVICE_H

#include "config.h"
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char last_key[8];
    uint32_t session_presses;
    uint32_t total_presses;
    uint16_t wpm;
    bool has_key;
} stats_snapshot_t;

void stats_init(void);
void stats_record_key_press(const char *key_name, uint32_t now_ms);
void stats_get_snapshot(stats_snapshot_t *snapshot);
esp_err_t stats_persist(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_STATS_DEVICE_H */
