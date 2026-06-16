# Claude Code Handoff - I2C0 Shared Bus and SSD1309 OLED

## Purpose

This file is the handoff marker for learning and reviewing the I2C0 shared bus
and SSD1309 OLED code implemented by Codex. Start here, then read the files in
the order below.

## Current State

Task: `.trellis/tasks/06-16-i2c0-shared-bus-ssd1309`

Status: implemented, built successfully, committed.

Key commits, newest first:

- `7861e72` - fix SSD1309 bitmap packing and add latest schematic PDF
- `d7ddff6` - document the Trellis task PRD
- `831f5ba` - document shared I2C/display firmware contract
- `a619766` - add shared I2C bus and SSD1309 display support

## Read Order

1. `.trellis/tasks/06-16-i2c0-shared-bus-ssd1309/prd.md`
2. `docs/hardware/SCH_Schematic1_2026-06-15.pdf`
3. `main/config.h`
4. `components/i2c/include/i2c_bus.h`
5. `components/i2c/i2c_bus.c`
6. `components/scheduler/scheduler.c`
7. `components/pose/pose_device.c`
8. `components/display/include/display_device.h`
9. `components/display/display_device.c`
10. `components/display/include/display_font.h`
11. `components/display/display_font.c`
12. `components/display/CMakeLists.txt`
13. `main/idf_component.yml`
14. `.trellis/spec/firmware/i2c-display-conventions.md`

## Confirmed Schematic Facts

Latest schematic copied into the repo:

```text
docs/hardware/SCH_Schematic1_2026-06-15.pdf
```

Confirmed from page 1:

- `SDA_S3` is ESP32-S3 `IO8`.
- `SCL_S3` is ESP32-S3 `IO9`.
- `BUZZER` is ESP32-S3 `IO10`.
- I2C bus has pull-ups `R5/R6 = 4.7k`.
- OLED and MPU6050 share the same I2C bus.
- OLED is a 4-pin I2C module: `GND`, `VCC`, `SCL`, `SDA`.
- MPU6050 uses address path `SDA` / `SCL`; code keeps probing `0x68`.

Relevant config:

```c
#define I2C0_SCL_PIN      GPIO_NUM_9
#define I2C0_SDA_PIN      GPIO_NUM_8
#define OLED_I2C_ADDR     0x3C
#define MPU6050_I2C_ADDR  0x68
#define BUZZER_GPIO       GPIO_NUM_10
```

## Core Data Flow

```text
app_main()
  -> vSchedInit()
     -> i2c_bus_init()
        -> i2c_new_master_bus()
     -> taskTable[] pfnInit callbacks
        -> display_init()
           -> i2c_bus_get_handle()
           -> esp_lcd_new_panel_io_i2c()
           -> esp_lcd_new_panel_ssd1309()
           -> esp_lcd_panel_init()
        -> pose_init()
           -> i2c_bus_get_handle()
           -> i2c_master_probe(..., 0x68, ...)
  -> vSchedStart()
```

The important architectural decision: only `components/i2c/i2c_bus.c` creates
I2C0. Display, pose, and future I2C devices must use `i2c_bus_get_handle()`.

## Shared I2C Bus

Files:

- `components/i2c/include/i2c_bus.h`
- `components/i2c/i2c_bus.c`

Public API:

```c
esp_err_t i2c_bus_init(void);
i2c_master_bus_handle_t i2c_bus_get_handle(void);
```

Learning points:

- `s_i2c0_bus` is a static global handle stored inside the component.
- `i2c_bus_init()` is idempotent: if the handle already exists, it returns
  `ESP_OK`.
- `i2c_bus_get_handle()` does not create the bus; it only returns the existing
  handle.
- `vSchedInit()` calls `ESP_ERROR_CHECK(i2c_bus_init())` before device init
  callbacks, so `display_init()` and `pose_init()` can safely fetch the handle.

## Pose Device Change

File: `components/pose/pose_device.c`

Before this task, `pose_init()` created its own I2C master bus. That was unsafe
because display also created I2C0.

Now:

```c
i2c_master_bus_handle_t bus_handle = i2c_bus_get_handle();
ESP_ERROR_CHECK(bus_handle ? ESP_OK : ESP_ERR_INVALID_STATE);
ESP_ERROR_CHECK(i2c_master_probe(bus_handle, MPU6050_I2C_ADDR, I2C0_TIMEOUT_MS));
```

The probe behavior is unchanged; only bus ownership changed.

## SSD1309 Display Init

File: `components/display/display_device.c`

The project uses managed component:

```yaml
waveshare/esp_oled_ssd1309:
  version: "^1.0.2"
```

Actual Waveshare header:

```c
#include "esp_oled_ssd1309.h"
```

Important init sequence:

```c
esp_lcd_new_panel_io_i2c(bus_handle, &io_cfg, &s_oled_io);
esp_lcd_new_panel_ssd1309(s_oled_io, &panel_cfg, &s_oled_panel);
esp_lcd_panel_init(s_oled_panel);
esp_lcd_panel_invert_color(s_oled_panel, true);
esp_lcd_panel_mirror(s_oled_panel, true, true);
```

Critical config:

- `io_cfg.dev_addr = OLED_I2C_ADDR`
- `io_cfg.control_phase_bytes = 1`
- `io_cfg.dc_bit_offset = 6`
- `io_cfg.lcd_cmd_bits = 8`
- `io_cfg.lcd_param_bits = 8`
- `esp_lcd_panel_ssd1309_config_t.height = 64`
- `panel_cfg.bits_per_pixel = 1`
- `panel_cfg.reset_gpio_num = -1` because the 4-pin OLED has no reset pin

## Text Drawing

Public display API:

```c
esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch);
esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text);
esp_err_t display_print_line(uint8_t line, const char *text);
```

There is no `draw_text` API in the Waveshare component. The only real flush API
is:

```c
esp_lcd_panel_draw_bitmap(panel, x0, y0, x1, y1, bitmap);
```

So SmartKB adds a thin text layer:

```text
display_font_16x24 row-major glyph
  -> font_to_page_bitmap()
  -> SSD1309 page-major bitmap bytes
  -> esp_lcd_panel_draw_bitmap()
```

## Font Data

Files:

- `components/display/include/display_font.h`
- `components/display/display_font.c`

Source:

```text
D:\keil5project\STM32_Test\16zhenti\APP\fonts.h
```

Format:

- Printable ASCII `0x20` through `0x7E`
- 95 glyphs
- 16 columns x 24 rows per glyph
- One `uint16_t` per row
- Row-major order

The font file is intentionally detailed and exceeds the normal 400-line new-file
guideline because it is extracted data and is easier to review per character.

## Critical Gotcha: Row-Major vs Page-Major

The source font is row-major:

```text
row 0: 16 bits
row 1: 16 bits
...
row 23: 16 bits
```

But the Waveshare SSD1309 driver sends bitmap data by pages:

```c
uint8_t page_start = y_start / 8;
uint8_t page_end = (y_end - 1) / 8;
size_t len = (y_end - y_start) * (x_end - x_start) * bits_per_pixel / 8;
```

That means the buffer must be arranged as:

```text
page 0, col 0..15
page 1, col 0..15
page 2, col 0..15
```

`font_to_page_bitmap()` performs this conversion. Without it, text compiles and
draws, but the glyphs are visually wrong.

Current guard:

```c
if ((x + DISPLAY_FONT_WIDTH) > DISPLAY_WIDTH ||
    (y + DISPLAY_FONT_HEIGHT) > DISPLAY_HEIGHT ||
    (y % 8) != 0) {
    return ESP_ERR_INVALID_ARG;
}
```

`y` must be 8-pixel page aligned.

## What To Teach / Review With User

Suggested learning order:

1. Why display and pose cannot both call `i2c_new_master_bus()`.
2. What a static component-owned handle means in `i2c_bus.c`.
3. How `vSchedInit()` ensures bus init happens before display/pose init.
4. How `esp_lcd_new_panel_io_i2c()` differs from `i2c_master_probe()`.
5. Why SSD1309 init uses `esp_lcd_panel_*` instead of handwritten commands.
6. Why `display_draw_text()` is only a loop over `display_draw_char()`.
7. Why the font conversion must be page-major before `draw_bitmap()`.

## Verification Already Run

`git diff --check` passed.

`idf.py build` passed and generated:

```text
build/smartkb.bin
```

Working build command used from Codex:

```powershell
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\tools\python\v5.5.4\venv'
$env:IDF_PYTHON_CHECK_CONSTRAINTS='0'
$script = C:\Espressif\tools\python\v5.5.4\venv\Scripts\python.exe D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\tools\activate.py --export | Select-Object -First 1
powershell -ExecutionPolicy Bypass -NoProfile -Command ". '$script'; cd 'D:\a_colleage\smatrkeyboard'; idf.py build"
```

Expected non-fatal environment warnings:

- ESP-IDF install directory `dubious ownership`
- ccache warning if ccache is not installed
- occasional Git shell warning after build; build still generated `smartkb.bin`

## Open Follow-Ups

- Hardware-test OLED orientation. If the screen is upside down or mirrored
  incorrectly, adjust only `esp_lcd_panel_mirror(s_oled_panel, true, true)`.
- Hardware-test text bit order. If characters appear horizontally reversed,
  review the `row_mask` bit order in `font_to_page_bitmap()`.
- Decide when `task_display()` should call `display_print_line()` with actual
  keyboard / pose / WiFi queue data.
- If more I2C devices are added, keep using `i2c_bus_get_handle()`; do not add a
  second `i2c_new_master_bus()` call.
