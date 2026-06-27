# Devboard Temporary Boot Mode

## Goal

Add a minimal, easy-to-remove firmware switch that lets the current SmartKB
firmware boot on a bare Espressif ESP32-S3 development board while the custom
keyboard PCB is not assembled.

## Requirements

* Provide one obvious temporary compile-time switch for devboard testing.
* When enabled, skip hardware modules that require the custom keyboard board:
  keyboard matrix, OLED display, MPU6050 pose sensor, buzzer, RGB LED, and
  dependent display/stats/pose tasks.
* Keep USB HID, CDC, WiFi, CFG, and AI tasks available for basic firmware and
  host-side testing where possible.
* Keep the change small and easy to remove later.

## Acceptance Criteria

* [ ] Firmware no longer aborts in `display_init()` on a bare ESP32-S3 devboard.
* [ ] The temporary switch is easy to find and clearly marked.
* [ ] Normal full-board behavior can be restored by changing one switch value.
* [ ] `idf.py build` passes.

## Definition of Done

* Build passes.
* No broad refactor.
* No permanent spec update required unless the temporary mode becomes a real
  supported build profile.

## Out of Scope

* Full Kconfig build profile.
* Hardware auto-detection.
* Runtime fallback for every missing peripheral.
* Final production-board cleanup.

## Technical Notes

* Failure observed on devboard: `display_init()` aborts at
  `esp_lcd_panel_init(s_oled_panel)` because SSD1309 I2C transaction fails on
  GPIO8/GPIO9.
* Likely impacted files:
  * `main/task_table.c`
  * possibly `main/config.h`
* Keep implementation intentionally temporary and localized.
