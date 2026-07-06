#ifndef SMARTKB_DISPLAY_DEVICE_H
#define SMARTKB_DISPLAY_DEVICE_H

#include "config.h"
#include "esp_err.h"
#include <stdbool.h>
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

/* astra/u8g2 混合方案：整屏 128x64 page-major buffer 一次刷出 */
esp_err_t display_flush_full(const uint8_t *buffer);

/* 调整面板镜像（astra 模式下关掉额外镜像，避免与 u8g2 旋转叠加翻转文字） */
esp_err_t display_set_mirror(bool mirror_x, bool mirror_y);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_DISPLAY_DEVICE_H */
