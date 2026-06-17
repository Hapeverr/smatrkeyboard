# 学习三个新驱动API — buzzer/wifi/rgb

## Goal

学习今天完成的三个驱动模块的**公开 API 和使用方法**，不深入底层实现。学完后根据学习情况给头文件补中文注释。

## What I already know

### Buzzer（蜂鸣器）

- **device 层**：`buzzer_init()` / `buzzer_start(freq, duty)` / `buzzer_stop()`
- **命令类型**：`buzzer_command_t { freq_hz, duration_ms, duty_percent }`
- **快捷工厂**：`buzzer_make_beep(duration_ms)` — 生成标准蜂鸣命令
- **app 层**：`task_buzzer()` + `buzzer_send_command()` 通过队列发命令
- 默认静音，只有显式发命令才响

### WiFi

- **device 层**：`wifi_init()` / `wifi_get_state()` / `wifi_get_status_text()`
- **状态枚举**：`IDLE → CONNECTING → RETRYING → ONLINE / FAILED`
- **状态结构**：`wifi_device_state_t { status, got_ip, retry_count, ip }`
- **app 层**：`task_wifi()` — 自动连接 + 状态追踪 + OLED 显示
- STA 模式，最大重试 10 次

### RGB LED（WS2812B）

- **device 层**：`rgb_init()` / `rgb_set_color()` / `rgb_set_rgb()` / `rgb_set_hsv()` / `rgb_set_brightness()` / `rgb_off()`
- **颜色类型**：`rgb_color_t { red, green, blue }`
- **命令类型**：`rgb_command_t { effect, color, brightness, period_ms, duration_ms }`
- **效果枚举**：`OFF / SOLID / BLINK / BREATH`
- **快捷工厂**：`rgb_make_color()` / `rgb_make_solid()` / `rgb_make_blink()` / `rgb_make_breath()` / `rgb_make_off()` + HSV 转换
- **app 层**：`task_rgb()` + `rgb_send_command()` 通过队列发命令

### 公共模式

- 三个驱动都遵循 device/app 双层架构
- device 层 = 纯硬件 API，app 层 = FreeRTOS 任务 + 命令队列
- 不要在 app 层直接调 device API（如 `ledc_*`、`led_strip_*`），而是通过命令队列

## Requirements

- 逐个学习三个驱动的公开 API：每个 API 干什么、参数什么意思、怎么调用
- 不深入 device 层 .c 实现细节（LEDC 配置、WiFi 事件回调、RMT 底层等）
- 学完后给 `.h` 头文件补中文注释
- 学习过程中用户随时提问互动

## Acceptance Criteria

- [ ] 用户理解每个 driver 的公开 API 用法
- [ ] 用户知道如何通过命令队列控制 buzzer/rgb
- [ ] 用户知道如何查询 wifi 状态
- [ ] 头文件中文注释补完

## Out of Scope

- LEDC/RMT/TCP/IP 底层实现细节
- device 层 .c 内部逻辑
- scheduler/queue 框架原理（已学过）

## Technical Notes

- 头文件位置：`components/{buzzer,wifi,rgb}/include/`
- app 层：`main/app/{buzzer,wifi,rgb}_app.{h,c}`
- 命令队列定义：`main/config.h` 的 `queueTable[]`
- Spec 合约：`.trellis/spec/firmware/{buzzer,wifi,rgb}-conventions.md`
