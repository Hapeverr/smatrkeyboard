#include "display_device.h"

#include "display_font.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_panel_ops.h"
#include "esp_oled_ssd1309.h"
#include "esp_log.h"
#include "i2c_bus.h"
#include <stdarg.h>
#include <stdio.h>

static const char *TAG = "display";

#define DISPLAY_WIDTH         64
#define DISPLAY_HEIGHT        128
#define DISPLAY_HW_WIDTH      128
#define DISPLAY_HW_HEIGHT     64
#define DISPLAY_CHAR_WIDTH    8
#define DISPLAY_CHAR_HEIGHT   12
#define DISPLAY_LINE_HEIGHT   DISPLAY_CHAR_HEIGHT
#define DISPLAY_LINE_COUNT    (DISPLAY_HEIGHT / DISPLAY_LINE_HEIGHT)
#define DISPLAY_CHAR_PAGES    (DISPLAY_CHAR_WIDTH / 8)
#define DISPLAY_CHAR_BYTES    ((DISPLAY_CHAR_WIDTH / 8) * DISPLAY_CHAR_HEIGHT)
#define DISPLAY_PRINTF_BUFFER 128

static esp_lcd_panel_io_handle_t s_oled_io;
static esp_lcd_panel_handle_t s_oled_panel;

static void font_to_small_portrait_bitmap(const uint16_t *glyph,
                                          uint8_t bitmap[DISPLAY_CHAR_BYTES])
{
    for (uint8_t page = 0; page < DISPLAY_CHAR_PAGES; page++) {
        for (uint8_t col = 0; col < DISPLAY_CHAR_HEIGHT; col++) {
            uint8_t column_bits = 0;

            for (uint8_t bit = 0; bit < 8; bit++) {
                uint8_t small_col = (uint8_t)(page * 8 + bit);
                uint8_t src_col = (uint8_t)(small_col * DISPLAY_FONT_WIDTH / DISPLAY_CHAR_WIDTH);
                uint8_t src_row = (uint8_t)((DISPLAY_CHAR_HEIGHT - 1 - col) *
                                            DISPLAY_FONT_HEIGHT / DISPLAY_CHAR_HEIGHT);
                uint16_t row_mask = (uint16_t)(1U << (DISPLAY_FONT_WIDTH - 1 - src_col));
                if ((glyph[src_row] & row_mask) != 0) {
                    column_bits |= (uint8_t)(1U << bit);
                }
            }

            bitmap[page * DISPLAY_CHAR_HEIGHT + col] = column_bits;
        }
    }
}

static esp_err_t display_require_panel(void)
{
    return s_oled_panel ? ESP_OK : ESP_ERR_INVALID_STATE;
}

void display_init(void)
{
    i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();
    ESP_ERROR_CHECK(bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE);

    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = OLED_I2C_ADDR,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .scl_speed_hz = I2C0_CLK_SPEED,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus_handle, &io_cfg, &s_oled_io));

    esp_lcd_panel_ssd1309_config_t ssd1309_cfg = {
        .height = DISPLAY_HW_HEIGHT,
    };
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
        .flags = {
            .reset_active_high = 0,
        },
        .vendor_config = &ssd1309_cfg,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1309(s_oled_io, &panel_cfg,
                                              &s_oled_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_oled_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_oled_panel, false, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_oled_panel, true));

    /* Clear GDDRAM to avoid power-on random pixels (black background, white text). */
    {
        uint8_t zero_row[128] = {0};
        for (int page = 0; page < 8; page++) {
            ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_oled_panel,
                            0, page * 8, DISPLAY_HW_WIDTH, (page + 1) * 8, zero_row));
        }
    }

    ESP_LOGI(TAG, "initialized (SSD1309 @ 0x%02X, logical %dx%d, hardware %dx%d)",
             OLED_I2C_ADDR, DISPLAY_WIDTH, DISPLAY_HEIGHT,
             DISPLAY_HW_WIDTH, DISPLAY_HW_HEIGHT);
}

esp_err_t display_flush_full(const uint8_t *buffer)
{
    esp_err_t ret = display_require_panel();
    if (ret != ESP_OK) {
        return ret;
    }
    if (buffer == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* astra/u8g2 混合方案入口：整屏 128x64 page-major buffer 一次刷出。
       u8g2（R1 竖屏）的 full buffer 与 SSD1309 GDDRAM 同为 page-major，
       可直接整块推送，无需逐字符旋转。 */
    return esp_lcd_panel_draw_bitmap(s_oled_panel, 0, 0,
                                     DISPLAY_HW_WIDTH, DISPLAY_HW_HEIGHT,
                                     buffer);
}

esp_err_t display_set_mirror(bool mirror_x, bool mirror_y)
{
    esp_err_t ret = display_require_panel();
    if (ret != ESP_OK) {
        return ret;
    }
    /* astra 用 u8g2 自身的旋转定向，需要 panel 不再叠加镜像，否则文字会被翻转。 */
    return esp_lcd_panel_mirror(s_oled_panel, mirror_x, mirror_y);
}

esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch)
{
    esp_err_t ret = display_require_panel();
    if (ret != ESP_OK) {
        return ret;
    }

    if ((x + DISPLAY_CHAR_WIDTH) > DISPLAY_WIDTH ||
        (y + DISPLAY_CHAR_HEIGHT) > DISPLAY_HEIGHT ||
        (x % 8) != 0) {
        return ESP_ERR_INVALID_ARG;
    }

    if (ch < DISPLAY_FONT_FIRST_CHAR || ch > DISPLAY_FONT_LAST_CHAR) {
        ch = '?';
    }

    uint8_t bitmap[DISPLAY_CHAR_BYTES];
    const uint16_t *glyph = display_font_16x24[ch - DISPLAY_FONT_FIRST_CHAR];
    font_to_small_portrait_bitmap(glyph, bitmap);

    uint8_t hw_x = y;
    uint8_t hw_y = (uint8_t)(DISPLAY_HW_HEIGHT - x - DISPLAY_CHAR_WIDTH);

    return esp_lcd_panel_draw_bitmap(s_oled_panel, hw_x, hw_y,
                                     hw_x + DISPLAY_CHAR_HEIGHT,
                                     hw_y + DISPLAY_CHAR_WIDTH,
                                     bitmap);
}

esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t cursor_x = x;
    while (*text != '\0' &&
           (cursor_x + DISPLAY_CHAR_WIDTH) <= DISPLAY_WIDTH) {
        esp_err_t ret = display_draw_char(cursor_x, y, *text);
        if (ret != ESP_OK) {
            return ret;
        }
        cursor_x += DISPLAY_CHAR_WIDTH;
        text++;
    }

    return ESP_OK;
}

esp_err_t display_print_line(uint8_t line, const char *text)
{
    if (line >= DISPLAY_LINE_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    /* 空格补齐整行宽度，一次绘制同时实现清行，避免残留乱码 */
    char padded[DISPLAY_WIDTH / DISPLAY_CHAR_WIDTH + 1];
    size_t max_chars = DISPLAY_WIDTH / DISPLAY_CHAR_WIDTH;
    size_t i = 0;

    if (text != NULL) {
        while (i < max_chars && text[i] != '\0') {
            padded[i] = text[i];
            i++;
        }
    }
    while (i < max_chars) {
        padded[i] = ' ';
        i++;
    }
    padded[max_chars] = '\0';

    return display_draw_text(0, (uint8_t)(line * DISPLAY_LINE_HEIGHT), padded);
}

esp_err_t display_printf(uint8_t line, const char *format, ...)
{
    if (format == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    char buf[DISPLAY_PRINTF_BUFFER];
    va_list args;
    va_start(args, format);
    (void)vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    return display_print_line(line, buf);
}
