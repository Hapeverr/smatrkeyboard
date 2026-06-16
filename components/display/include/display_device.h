#ifndef SMARTKB_DISPLAY_DEVICE_H
#define SMARTKB_DISPLAY_DEVICE_H

#include "config.h"
#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void display_init(void);
esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch);
esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text);
esp_err_t display_print_line(uint8_t line, const char *text);
esp_err_t display_printf(uint8_t line, const char *format, ...)
    __attribute__((format(printf, 2, 3)));

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_DISPLAY_DEVICE_H */
