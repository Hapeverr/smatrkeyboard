#ifndef SMARTKB_BUZZER_DEVICE_H
#define SMARTKB_BUZZER_DEVICE_H

#include "config.h"
#include "driver/ledc.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

void buzzer_init(void);
esp_err_t buzzer_start(uint32_t freq_hz, uint8_t duty_percent);
esp_err_t buzzer_stop(void);

typedef struct {
    uint32_t freq_hz;
    uint32_t duration_ms;
    uint8_t duty_percent;
} buzzer_command_t;

buzzer_command_t buzzer_make_beep(uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_BUZZER_DEVICE_H */
