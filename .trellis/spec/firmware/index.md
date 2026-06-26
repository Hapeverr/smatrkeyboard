# Firmware Layer - ESP32-S3 Firmware Guidelines

> SmartKB firmware-layer coding contracts. These supplement the generic
> backend/frontend specs with embedded-specific conventions.

---

## Available Specs

| Spec | Purpose | When to Read |
|---|---|---|
| [TinyUSB HID Conventions](./tinyusb-hid-conventions.md) | USB HID keyboard driver implementation contract | Before editing USB HID code |
| [I2C Bus and SSD1309 Display Conventions](./i2c-display-conventions.md) | Shared I2C0 bus and SSD1309 OLED contracts | Before editing `components/i2c/`, display, pose, or other I2C devices |
| [Buzzer Conventions](./buzzer-conventions.md) | LEDC buzzer API and alarm command queue contract | Before editing `components/buzzer/`, `main/app/buzzer_app.*`, or future posture/AI alarm code |
| [WiFi Conventions](./wifi-conventions.md) | WiFi STA connection, state API, and IoT readiness contract | Before editing `components/wifi/`, `main/app/wifi_app.*`, or future MQTT / HTTP upload code |
| [RGB LED Conventions](./rgb-conventions.md) | WS2812B RGB LED API and lighting command queue contract | Before editing `components/rgb/`, `main/app/rgb_app.*`, or future visual status / personalization code |
| [Keyboard Local Experience Conventions](./keyboard-conventions.md) | Fn layer, keyboard event fan-out, local stats, and OLED keyboard status contract | Before editing keyboard app/HID layer behavior, stats, OLED keyboard feedback, or future macros |
| [CDC Protocol Layer Conventions](./cdc-conventions.md) | USB CDC serial protocol, command routing, cdc_app + cfg_app tasks | Before editing CDC components, app layer serial communication, or PC App protocol |

---

## Pre-Development Checklist

- [ ] TinyUSB is a managed component (`main/idf_component.yml`), not built into ESP-IDF.
- [ ] `tusb_config.h` is available through the global include path.
- [ ] `CONFIG_TINYUSB_ENABLED=y` is enabled when editing USB code.
- [ ] I2C0 devices use `i2c_bus_get_handle()` instead of creating their own master bus.
- [ ] Buzzer users send `buzzer_command_t` through `ctx->qhBuzzerCommand` instead of calling LEDC directly.
- [ ] WiFi/MQTT users wait for `wifi_get_state()` to report `WIFI_DEVICE_ONLINE` before cloud traffic.
- [ ] RGB users send `rgb_command_t` through `ctx->qhRgbCommand` instead of calling `led_strip_*` directly.
- [ ] Keyboard event fan-out to HID/stats/display uses non-blocking queue sends.
- [ ] Fn/local actions use the HID-layer action dispatch path and do not emit `KC_FN` as a host key.
- [ ] Device layer does not call FreeRTOS task/queue APIs such as `xTaskCreate`, `vTaskDelay`, or `xQueueSend`.
- [ ] New files stay under 400 lines unless generated data or reviewability justifies an exception.
- [ ] USB CDC composite devices use IAD descriptors and non-conflicting endpoint numbers.
- [ ] CDC protocol commands follow `CMD[:payload]\n` format with 512-byte line buffer.
- [ ] CDC commands route through existing app queues; cdc_app does not call hardware APIs directly.
- [ ] AI HTTP calls wait for `wifi_get_state().status == WIFI_DEVICE_ONLINE` before proceeding.
- [ ] AI configuration (API key/endpoint) is persisted to NVS `"smartkb"` partition by cfg_app.
- [ ] Translation mode keyboard capture does not block HID output path for non-translate keys.

---

## Quality Check

- [ ] `idf.py build` passes with zero errors.
- [ ] Unused parameters are explicitly suppressed with `(void)param;` when needed.
- [ ] Array declaration order remains safe for C `sizeof`-based counts.
- [ ] TinyUSB descriptor callback names strictly match the TinyUSB contract.
- [ ] Buzzer boot remains silent unless a command is explicitly sent.
- [ ] WiFi status text fits the 8-character portrait OLED line.
- [ ] RGB boot remains off unless a command is explicitly sent.
- [ ] OLED keyboard status strings fit the 8-character portrait line budget.
- [ ] USB descriptor endpoint addresses are non-conflicting across all interfaces.
- [ ] CDC command queue producers use non-blocking sends (`xQueueSend(..., 0)`).
- [ ] CDC device layer (cdc_device.c) calls zero FreeRTOS APIs.
- [ ] ai_client component (device layer) calls zero FreeRTOS APIs.
- [ ] Queue slot counts match across `config.h`, `task_table.c`, and `scheduler.c`.
- [ ] `idf.py build` passes with zero errors after USB descriptor changes.
