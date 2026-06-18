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
