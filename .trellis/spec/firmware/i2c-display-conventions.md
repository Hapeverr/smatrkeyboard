# I2C Bus and SSD1309 Display Conventions

## 1. Scope / Trigger

Use this contract when editing `components/i2c/`, adding an I2C peripheral, or
changing display code that talks to the SSD1309 OLED.

## 2. Signatures

Shared I2C0 bus API:

```c
esp_err_t i2c_bus_init(void);
i2c_master_bus_handle_t i2c_bus_get_handle(void);
```

SSD1309 display API:

```c
void display_init(void);
esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch);
esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text);
esp_err_t display_print_line(uint8_t line, const char *text);
```

## 3. Contracts

- `i2c_bus_init()` is the only project code that calls `i2c_new_master_bus()`.
- `vSchedInit()` calls `i2c_bus_init()` before invoking any task-table
  `pfnInit` callback, so `display_init()` and `pose_init()` can assume the bus
  exists.
- I2C pins and addresses live in `main/config.h`.
- Display uses `waveshare/esp_oled_ssd1309` through ESP-IDF `esp_lcd_panel`.
- SSD1309 panel IO must set `dc_bit_offset = 6`.
- SSD1309 panel config must use `esp_lcd_panel_ssd1309_config_t.height = 64`.
- Display init must call `esp_lcd_panel_invert_color(panel, true)` and
  `esp_lcd_panel_mirror(panel, true, true)`.
- Text drawing is a thin bitmap layer over `esp_lcd_panel_draw_bitmap()`.
- Extracted font data files may exceed the normal 400-line guideline when the
  expanded formatting improves glyph reviewability.
- The 16x24 font source is row-major `uint16_t` data, but SSD1309 bitmap flushes
  are page-major: convert rows into 8-pixel page bytes before calling
  `esp_lcd_panel_draw_bitmap()`.

## 4. Validation & Error Matrix

| Condition | Behavior |
| --- | --- |
| `i2c_bus_get_handle()` returns `NULL` in a device init | fail with `ESP_ERR_INVALID_STATE` |
| `i2c_new_master_bus()` fails | log error and return the ESP-IDF error |
| text pointer is `NULL` | return `ESP_ERR_INVALID_ARG` |
| character rectangle exceeds 128x64 display bounds | return `ESP_ERR_INVALID_ARG` |
| character y coordinate is not 8-pixel page aligned | return `ESP_ERR_INVALID_ARG` |
| unsupported character is requested | draw `?` |

## 5. Good / Base / Bad Cases

Good: one shared I2C0 bus is created by `components/i2c`, and display/pose only
obtain the handle with `i2c_bus_get_handle()`.

Base: a new I2C peripheral probes or attaches a device using the shared bus and
keeps its address in `main/config.h`.

Bad: a device module calls `i2c_new_master_bus()` directly. The second module on
I2C0 can fail at runtime because the bus is already installed.

## 6. Tests Required

- `git diff --check` must pass.
- `idf.py build` must pass with zero errors.
- Search for `i2c_new_master_bus`; only `components/i2c/i2c_bus.c` should call
  it.
- Search display init for `esp_lcd_panel_invert_color(..., true)` and
  `esp_lcd_panel_mirror(..., true, true)`.

## 7. Wrong vs Correct

Wrong:

```c
void pose_init(void)
{
    i2c_master_bus_handle_t bus = NULL;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));
}
```

Correct:

```c
void pose_init(void)
{
    i2c_master_bus_handle_t bus = i2c_bus_get_handle();
    ESP_ERROR_CHECK(bus ? ESP_OK : ESP_ERR_INVALID_STATE);
    ESP_ERROR_CHECK(i2c_master_probe(bus, MPU6050_I2C_ADDR, I2C0_TIMEOUT_MS));
}
```
