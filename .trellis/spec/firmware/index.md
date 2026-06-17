# Firmware Layer — ESP32-S3 嵌入式固件规范

> SmartKB 项目的固件层编码规范。补充通用的 backend/frontend spec，覆盖嵌入式特有约定。

---

## 可用规范

| 规范 | 用途 | 什么时候读 |
|------|------|-----------|
| [TinyUSB HID 约定](./tinyusb-hid-conventions.md) | USB HID 键盘驱动实现规范 | 写/改 USB HID 相关代码前 |
| [I2C Bus and SSD1309 Display Conventions](./i2c-display-conventions.md) | Shared I2C0 bus and SSD1309 OLED contracts | Before editing `components/i2c/`, display, pose, or other I2C devices |
| [Buzzer Conventions](./buzzer-conventions.md) | LEDC buzzer API and alarm command queue contract | Before editing `components/buzzer/`, `main/app/buzzer_app.*`, or future posture/AI alarm code |

---

## 预开发检查清单

在 `components/hid/` 或任何 USB 相关模块写代码前：

- [ ] TinyUSB 是托管组件（`main/idf_component.yml`），不是 ESP-IDF 内置
- [ ] `tusb_config.h` 在全局 include 路径下（根 `CMakeLists.txt` 的 `include_directories`）
- [ ] menuconfig 已开 `CONFIG_TINYUSB_ENABLED=y`
- [ ] I2C0 devices use `i2c_bus_get_handle()` instead of creating their own master bus
- [ ] Buzzer users send `buzzer_command_t` through `ctx->qhBuzzerCommand` instead of calling LEDC directly
- [ ] device 层不调 FreeRTOS API（xTaskCreate / vTaskDelay / xQueueSend）
- [ ] 新文件不超过 400 行（拆！）

---

## 质量检查

- [ ] `idf.py build` 零错误零警告
- [ ] 所有 `(void)param;` 抑制未使用参数警告
- [ ] 数组声明顺序满足 C 语言 `sizeof` 依赖
- [ ] USB 描述符回调函数名严格匹配 TinyUSB 约定
- [ ] Buzzer boot remains silent unless a command is explicitly sent
