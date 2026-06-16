# I2C0 Shared Bus and SSD1309 OLED Adapter

## Goal

Fix the SmartKB I2C0 wiring and runtime ownership so display and pose devices share one ESP-IDF I2C master bus safely, then adapt the display device to the 4-pin I2C SSD1309 OLED while preserving the existing device/app layering.

## What I already know

* `SCL_S3` must be GPIO9 and `SDA_S3` must be GPIO8 per the schematic.
* The current GPIO38/GPIO39 I2C pin assignment is wrong and conflicts with keyboard matrix columns.
* Display and pose both use I2C0, so each calling `i2c_new_master_bus()` independently can fail when the second module initializes.
* A new `components/i2c/` shared bus component should initialize I2C0 once and expose a getter for display and pose.
* `display_device` must target a 4-pin I2C SSD1309 OLED at address `0x3C`.
* `pose_device` must keep probing `0x68`.
* Scheduler initialization must call the shared I2C bus init before `display_init()` and `pose_init()`.
* `main/config.h` currently defines `I2C0_SCL_PIN` as `GPIO_NUM_39` and `I2C0_SDA_PIN` as `GPIO_NUM_38`.
* `COL_GPIO_12` and `COL_GPIO_13` currently use GPIO38/GPIO39, confirming the conflict.
* `components/display/display_device.c` currently creates its own I2C master bus, probes `OLED_I2C_ADDR`, and logs success.
* `components/pose/pose_device.c` currently creates its own I2C master bus, probes `MPU6050_I2C_ADDR`, and logs success.
* `main/task_table.c` initializes device modules through `taskTable[]`; display currently initializes before pose.
* `main/app/display_app.c` is currently a task stub and does not render or send OLED command/data yet.

## Assumptions (temporary)

* The shared I2C bus component should be a device-layer component and must not call FreeRTOS APIs.
* It is acceptable for `i2c_bus_init()` to be idempotent so future init ordering changes do not double-create the bus.
* Display SSD1309 support means wiring the I2C device handle and basic initialization path first; full graphics/rendering behavior is limited to what the existing display module already supports unless the code shows otherwise.

## Open Questions

* None.

## Requirements (evolving)

* Update `main/config.h` I2C pins to `SCL_S3 = GPIO9` and `SDA_S3 = GPIO8`.
* Add `components/i2c/` with an I2C0 shared bus API.
* Ensure the shared bus is initialized once and can be retrieved by display and pose device code.
* Refactor display device code to stop creating its own bus and use the shared bus handle.
* Configure display for I2C address `0x3C`.
* Use the `waveshare/esp_oled_ssd1309^1.0.2` managed component for SSD1309 support.
* Use the ESP-IDF `esp_lcd_panel` flow:
  * `esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io)` with `dc_bit_offset = 6`.
  * `esp_lcd_new_panel_ssd1309(io, &cfg, &panel)` with `height = 64`.
  * `esp_lcd_panel_init(panel)` for the vendor init sequence.
  * `esp_lcd_panel_invert_color(panel, true)` because SSD1309 must be inverted.
  * `esp_lcd_panel_mirror(panel, true, true)` to flip display orientation.
  * `esp_lcd_panel_draw_bitmap(panel, x0, y0, x1, y1, buf)` as the only screen update primitive.
* Add display text helpers over bitmap drawing:
  * `display_draw_char(x, y, ch)`.
  * `display_draw_text(x, y, text)`.
  * A convenience API for printing one line of text.
* Extract the needed ASCII font data from `D:\keil5project\STM32_Test\16zhenti\APP\fonts.h` into a SmartKB-owned display font file rather than copying the external Keil header wholesale.
* Preserve the STM32 font data format semantics: `uint16_t` array, 16 columns x 24 rows per character, row-major, ASCII order.
* Keep extracted font data readable for review; font data files are allowed to exceed the normal 400-line new-file guideline.
* Convert each row-major font glyph from `uint16_t` rows into SSD1309 page-major bitmap bytes, then flush with `esp_lcd_panel_draw_bitmap()`.
* Refactor pose device code to stop creating its own bus and keep its `0x68` probe behavior.
* Update CMake dependencies so display and pose can depend on the new I2C bus component.
* Update scheduler init order so shared I2C bus init happens before display and pose init.
* Keep device layer free of FreeRTOS API calls.
* Keep new files at or below 400 lines.

## Acceptance Criteria (evolving)

* [x] `main/config.h` uses GPIO9 for SCL and GPIO8 for SDA.
* [x] Display and pose do not call `i2c_new_master_bus()` directly.
* [x] Shared I2C0 bus is initialized before display and pose device initialization.
* [x] Display attaches to address `0x3C` over I2C.
* [x] Display uses `waveshare/esp_oled_ssd1309` and initializes through `esp_lcd_panel`.
* [x] Display init applies invert-color and mirror settings.
* [x] Display exposes bitmap-backed character/text/line print helpers.
* [x] Pose probe at `0x68` still exists.
* [x] `idf.py build` passes with zero errors.

## Definition of Done

* Build passes with the project ESP-IDF command.
* Relevant Trellis specs are followed.
* Docs/spec notes are updated if a reusable I2C bus convention emerges.
* Changes are committed after implementation and verification.

## Out of Scope (explicit)

* Implementing a full OLED UI beyond basic text drawing helpers.
* Copying the external Keil `fonts.h` file wholesale into this repo.
* Changing keyboard matrix behavior except resolving the I2C pin conflict.
* Adding FreeRTOS queues/tasks for I2C access.

## Technical Notes

* Initial PRD seeded from the user request on 2026-06-16.
* Inspected `main/config.h`, `components/display/display_device.c`, `components/pose/pose_device.c`, `components/scheduler/scheduler.c`, `main/task_table.c`, and relevant CMake files.
* Existing specs require device/app separation, central hardware constants in `main/config.h`, component headers under `include/`, and `idf.py build` verification.
* New shared I2C component is infrastructure/device-layer code, not an app task; it should not be added to `taskTable[]`.
* User supplied SSD1309 approach from Claude: use Waveshare managed component over ESP-IDF `esp_lcd_panel`; no direct text API exists, only bitmap drawing.
* `main/idf_component.yml` already declares managed dependencies and currently contains `espressif/tinyusb`.
* `managed_components/` currently contains `espressif__tinyusb`; the OLED dependency should be added through the ESP-IDF component manager manifest.
* User chose the font approach: extract/re-encode needed ASCII glyph data into a SmartKB-owned display font file.
* External font source `D:\keil5project\STM32_Test\16zhenti\APP\fonts.h` is readable in this environment. It contains printable ASCII from space (`0x20`) through tilde (`0x7E`), 95 glyphs total, 24 `uint16_t` rows per glyph.
* Actual Waveshare header is `esp_oled_ssd1309.h`; vendor config type is `esp_lcd_panel_ssd1309_config_t`.
* Verification: `git diff --check` passed; `idf.py build` passed on 2026-06-16 and generated `build/smartkb.bin`.
* User clarified that extracted font data does not need to stay under 400 lines; detailed per-character formatting is preferred for this file.
* OLED code review found that SSD1309 `draw_bitmap()` expects page-major bytes, so text rendering converts the detailed row-major font into page/column order at draw time.

## Technical Approach

* Add an `i2c` infrastructure component with `i2c_bus_init()` and `i2c_bus_get_handle()`.
* Call `i2c_bus_init()` once from scheduler initialization before walking `taskTable[]` init functions.
* Refactor display and pose device init functions to consume the shared bus handle.
* Add `waveshare/esp_oled_ssd1309^1.0.2` to `main/idf_component.yml`.
* Implement SSD1309 display init through `esp_lcd_panel` and expose minimal text helpers that render the extracted 16x24 font into bitmap buffers.

## Decision (ADR-lite)

**Context**: Display and pose both need I2C0, and the SSD1309 OLED should not be driven by handwritten command sequences when a component exists.

**Decision**: Use one shared I2C0 bus component, initialize it before display/pose, and use the Waveshare SSD1309 component through ESP-IDF `esp_lcd_panel`. Extract the printable ASCII font data into SmartKB-owned display font files instead of copying the Keil header directly.

**Consequences**: The design avoids double-owning I2C0 and keeps display code on a maintained panel framework. It adds one managed dependency and a small local font conversion layer. Text drawing remains bitmap-based and intentionally minimal.

## Implementation Plan

1. Add the `i2c` component and wire scheduler/main CMake dependencies.
2. Fix I2C pins in `main/config.h` and initialize the shared bus before device init callbacks.
3. Refactor pose to use the shared bus and keep MPU6050 probe.
4. Add the Waveshare dependency and refactor display to create SSD1309 panel IO/panel handles from the shared bus.
5. Extract printable ASCII font data into display-owned files and implement `display_draw_char`, `display_draw_text`, and line print helpers.
6. Run formatting/basic checks and `idf.py build`.
