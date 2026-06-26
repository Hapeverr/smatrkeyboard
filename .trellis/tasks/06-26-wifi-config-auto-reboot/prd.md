# Auto Reboot After WiFi Config Save

## Goal

When the user saves WiFi SSID or password through the existing CDC/PC App CFG flow, SmartKB should automatically perform a soft reboot so the newly persisted NVS WiFi credentials take effect without requiring the user to manually send `REBOOT` or press reset.

## What I Already Know

* WiFi runs in STA mode and reads `wifi_ssid` / `wifi_password` from NVS during `wifi_init()`.
* If NVS values are absent, WiFi falls back to `WIFI_SSID` / `WIFI_PASSWORD` in `main/config.h`.
* `wifi_init()` is called once by the scheduler task table during startup.
* `cdc_app` routes `CFG:wifi:ssid:*` and `CFG:wifi:pwd:*` into `cfg_command_t` values with NVS keys `wifi_ssid` and `wifi_password`.
* `cfg_app` writes config values to NVS and replies `CFG:ok`.
* `cdc_app` already supports a `REBOOT` command using `esp_restart()` after a short delay.

## Requirements

* After successfully saving `wifi_ssid` or `wifi_password` to NVS, firmware automatically reboots.
* The firmware must send `CFG:ok` before rebooting so the PC App/serial user receives confirmation.
* Non-WiFi CFG saves, such as `api_key` and `api_endpoint`, must not auto reboot.
* Failed NVS writes must not reboot.
* The change should reuse the existing soft reboot style used by the `REBOOT` command.

## Acceptance Criteria

* [ ] `CFG:wifi:ssid:<value>` writes NVS, replies `CFG:ok`, then calls `esp_restart()` after a short delay.
* [ ] `CFG:wifi:pwd:<value>` writes NVS, replies `CFG:ok`, then calls `esp_restart()` after a short delay.
* [ ] `CFG:key:<value>` and `CFG:endpoint:<value>` still reply `CFG:ok` without reboot.
* [ ] `idf.py build` passes.

## Definition of Done

* Code follows existing app/device layering.
* No hardware API is moved into device-inappropriate places.
* Spec update considered; update only if this becomes a durable convention.
* Work is committed before finish-work.

## Technical Approach

Add a small key check in `cfg_app.c` after successful NVS commit. For WiFi credential keys, write `CFG:ok`, delay briefly to let CDC transmit, then call `esp_restart()`.

## Decision (ADR-lite)

Context: WiFi credentials are consumed only during `wifi_init()`, which runs once at boot.

Decision: Auto reboot only for WiFi credential CFG keys after a successful NVS commit.

Consequences: The user gets immediate effect with minimal code. API configuration remains non-disruptive.

## Out of Scope

* Live WiFi reconnect without reboot.
* PC App UI changes.
* Changing the CDC protocol format.
* Changing default WiFi credentials in `config.h`.

## Technical Notes

* Relevant files:
  * `main/app/cfg_app.c`
  * `main/app/cdc_app.c`
  * `components/wifi/wifi_device.c`
  * `main/config.h`
* Relevant specs:
  * `.trellis/spec/firmware/index.md`
  * `.trellis/spec/firmware/wifi-conventions.md`
  * `.trellis/spec/firmware/cdc-conventions.md`
  * `.trellis/spec/backend/quality-guidelines.md`
