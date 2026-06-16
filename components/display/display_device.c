#include "display_device.h"

#include "display_font.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_panel_ops.h"
#include "esp_oled_ssd1309.h"
#include "esp_log.h"
#include "i2c_bus.h"
#include <string.h>

static const char *TAG = "display";

#define DISPLAY_WIDTH         128
#define DISPLAY_HEIGHT        64
#define DISPLAY_LINE_HEIGHT   DISPLAY_FONT_HEIGHT
#define DISPLAY_LINE_COUNT    (DISPLAY_HEIGHT / DISPLAY_LINE_HEIGHT)
#define DISPLAY_CHAR_BYTES    ((DISPLAY_FONT_WIDTH / 8) * DISPLAY_FONT_HEIGHT)

static esp_lcd_panel_io_handle_t s_oled_io;
static esp_lcd_panel_handle_t s_oled_panel;

static void font_row_to_bytes(uint16_t row, uint8_t *out)
{
    out[0] = (uint8_t)(row >> 8);
    out[1] = (uint8_t)(row & 0xFF);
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
        .height = DISPLAY_HEIGHT,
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
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_oled_panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_oled_panel, true, true));

    ESP_LOGI(TAG, "initialized (SSD1309 @ 0x%02X, %dx%d)",
             OLED_I2C_ADDR, DISPLAY_WIDTH, DISPLAY_HEIGHT);
}

esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch)
{
    esp_err_t ret = display_require_panel();
    if (ret != ESP_OK) {
        return ret;
    }

    if ((x + DISPLAY_FONT_WIDTH) > DISPLAY_WIDTH ||
        (y + DISPLAY_FONT_HEIGHT) > DISPLAY_HEIGHT) {
        return ESP_ERR_INVALID_ARG;
    }

    if (ch < DISPLAY_FONT_FIRST_CHAR || ch > DISPLAY_FONT_LAST_CHAR) {
        ch = '?';
    }

    uint8_t bitmap[DISPLAY_CHAR_BYTES];
    const uint16_t *glyph = display_font_16x24[ch - DISPLAY_FONT_FIRST_CHAR];
    for (uint8_t row = 0; row < DISPLAY_FONT_HEIGHT; row++) {
        font_row_to_bytes(glyph[row], &bitmap[row * 2]);
    }

    return esp_lcd_panel_draw_bitmap(s_oled_panel, x, y,
                                     x + DISPLAY_FONT_WIDTH,
                                     y + DISPLAY_FONT_HEIGHT,
                                     bitmap);
}

esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t cursor_x = x;
    while (*text != '\0' &&
           (cursor_x + DISPLAY_FONT_WIDTH) <= DISPLAY_WIDTH) {
        esp_err_t ret = display_draw_char(cursor_x, y, *text);
        if (ret != ESP_OK) {
            return ret;
        }
        cursor_x += DISPLAY_FONT_WIDTH;
        text++;
    }

    return ESP_OK;
}

esp_err_t display_print_line(uint8_t line, const char *text)
{
    if (line >= DISPLAY_LINE_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    return display_draw_text(0, line * DISPLAY_LINE_HEIGHT, text);
}
