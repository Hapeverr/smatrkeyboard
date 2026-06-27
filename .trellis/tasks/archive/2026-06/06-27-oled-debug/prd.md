# OLED Debug: Display Not Lighting Up

## Goal

Diagnose and fix why the SSD1309 OLED display does not light up after flashing firmware to the SmartKB custom PCB.

## What I Already Know

* `SMARTKB_DEVBOARD_MODE` = `0` (full board mode, display task IS enabled)
* I2C0 pins: GPIO8 (SDA), GPIO9 (SCL) @ 100kHz
* OLED address: 0x3C (SSD1309)
* Display uses `waveshare/esp_oled_ssd1309` via ESP-IDF `esp_lcd_panel`
* `display_init()` chain: get I2C bus → `esp_lcd_new_panel_io_i2c` → `esp_lcd_new_panel_ssd1309` → `esp_lcd_panel_init` → invert + mirror
* All steps use `ESP_ERROR_CHECK` — **any failure aborts the boot**
* Display task shows 8 lines: SmartKB / WiFi / Key / WPM / CNT / status / pose / counter
* Refresh rate: 200ms
* `vSchedInit()` calls `i2c_bus_init()` before `display_init()`

## Assumptions (temporary)

* The firmware boots at all (not crashing elsewhere before reaching display)
* The OLED is physically connected to the correct I2C pins on the PCB

## Open Questions

* What does the serial monitor log show? Does the boot reach past `display_init()`?
* Is this the real custom PCB, or still the bare devboard?
* Has the OLED ever worked before with this hardware?

## Requirements (evolving)

* OLED lights up and shows "SmartKB" on line 0 after boot

## Acceptance Criteria (evolving)

* [ ] `idf.py build` passes
* [ ] OLED displays content after flashing

## Out of Scope

* Rewriting display driver architecture
* Changing to a different display type

## Technical Notes

* `display_device.c` — SSD1309 panel init
* `display_app.c` — display task (8-line status UI)
* `config.h` — I2C pins, OLED address
* `task_table.c` — task registration with `SMARTKB_DEVBOARD_MODE`
* `i2c-display-conventions.md` — I2C/display spec contract
