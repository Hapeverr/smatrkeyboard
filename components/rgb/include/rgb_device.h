#ifndef SMARTKB_RGB_DEVICE_H
#define SMARTKB_RGB_DEVICE_H

#include "config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} rgb_color_t;

typedef enum {
    RGB_EFFECT_OFF = 0,
    RGB_EFFECT_SOLID,
    RGB_EFFECT_BLINK,
    RGB_EFFECT_BREATH,
} rgb_effect_t;

typedef struct {
    rgb_effect_t effect;
    rgb_color_t color;
    uint8_t brightness;
    uint32_t period_ms;
    uint32_t duration_ms;
} rgb_command_t;

void rgb_init(void);
esp_err_t rgb_set_brightness(uint8_t brightness);
uint8_t rgb_get_brightness(void);
esp_err_t rgb_set_color(rgb_color_t color);
esp_err_t rgb_set_rgb(uint8_t red, uint8_t green, uint8_t blue);
esp_err_t rgb_set_hsv(uint16_t hue, uint8_t saturation, uint8_t value);
esp_err_t rgb_off(void);

rgb_color_t rgb_make_color(uint8_t red, uint8_t green, uint8_t blue);
rgb_color_t rgb_color_from_hsv(uint16_t hue, uint8_t saturation, uint8_t value);
rgb_command_t rgb_make_off(void);
rgb_command_t rgb_make_solid(rgb_color_t color, uint8_t brightness);
rgb_command_t rgb_make_blink(rgb_color_t color, uint8_t brightness,
                             uint32_t period_ms, uint32_t duration_ms);
rgb_command_t rgb_make_breath(rgb_color_t color, uint8_t brightness,
                              uint32_t period_ms, uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_RGB_DEVICE_H */
