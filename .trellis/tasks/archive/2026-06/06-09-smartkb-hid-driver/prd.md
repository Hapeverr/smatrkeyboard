# SmartKB HID 键盘驱动 — TinyUSB USB 上报

## Goal

实现 ESP32-S3 通过 USB HID 协议向电脑上报按键事件，让 SmartKB 成为一把真正能被电脑识别的 USB 键盘。

## What I already know

### 工程现状
- keyboard_device.c ✅ 已完成 — 6×16 矩阵扫描，输出 `keyboard_event_t {row, col, pressed}`
- scheduler ✅ 已完成 — `qhKeyboardHid` 队列已创建，留给 app 层用
- hid_device.c ❌ 空壳 — 只有一句 "TinyUSB stub — enumeration out of scope"
- task_table.c ✅ hid task 已注册，留给 app 层连管子
- 硬件未到手 — 本任务只做到编译通过，不调试

### 参考工程
- `D:\a_colleage\esp-iot-solution-reference\examples\usb\device\usb_hid_device\`
  - 完整的 TinyUSB HID 键盘+鼠标双报告实现
  - 包含 USB 描述符、TinyUSB 配置、回调函数

### 技术选型
- ESP32-S3 原生 USB OTG 支持
- TinyUSB 栈（ESP-IDF 内置）
- 标准 USB HID Boot Protocol Keyboard（6KRO）

## Decisions Made

| # | 决策 | 选择 | 理由 |
|---|------|------|------|
| 1 | 本任务范围 | 只做 `components/hid/` 驱动层 | 硬件未到，app 层后续另给规范 |
| 2 | USB VID/PID | VID=0x303A (Espressif), PID=0x4002 | 开发/原型阶段用 Espressif 官方测试值 |
| 3 | 键盘报告格式 | 标准 boot keyboard（8字节：modifier+reserved+6keycode） | 6KRO，不搞复杂报告描述符 |
| 4 | 修饰键策略 | `hid_keyboard_report(modifier, keycode[6])` API 直接传参 | device 层不猜键码含义，交给 app 层决定 |

## Requirements

- `hid_device.c` 实现 TinyUSB 初始化（USB PHY + TinyUSB stack + 内部 HID 任务）
- 暴露 `hid_keyboard_report(modifier, keycode[6])` API 给 app 层调用
- USB 描述符完整（设备/配置/HID 报告/字符串），电脑能识别为键盘
- 报告描述符使用标准 boot keyboard（TUD_HID_REPORT_DESC_KEYBOARD）

## Acceptance Criteria

- [ ] `idf.py build` 零错误通过
- [ ] `hid_device.h` 暴露的 API：`hid_init()` 和 `hid_keyboard_report()`
- [ ] 代码架构符合现有 device/app 分层规范

## Definition of Done

- 代码通过编译
- 新文件不超过 400 行/个

## Out of Scope (explicit)

- 蓝牙 HID
- 鼠标功能
- 全键无冲 (NKRO)
- LED 指示灯 (CapsLock/NumLock)
- 多媒体键
- menuconfig 手动开启 TinyUSB（告知用户步骤，不自动改 sdkconfig）

## Implementation Plan

### 文件清单（全部在 `components/hid/` 下）

| 文件 | 动作 | 说明 |
|------|------|------|
| `tusb_config.h` | 新建 | TinyUSB 设备配置 |
| `usb_descriptors.h` | 新建 | 描述符枚举定义 |
| `usb_descriptors.c` | 新建 | USB 设备/配置/HID/字符串描述符 |
| `include/hid_device.h` | 修改 | 添加 `hid_init()` 和 `hid_keyboard_report()` API |
| `hid_device.c` | 重写 | TinyUSB 初始化 + 键盘报告发送 + 回调 |
| `CMakeLists.txt` | 修改 | 添加 tinyusb 依赖 + 新源文件 |

### device 层 API（给后续 app 层用）

```c
void hid_init(void);   // 初始化 USB PHY + TinyUSB + 内部任务
void hid_keyboard_report(uint8_t modifier, const uint8_t keycode[6]);  // 发键盘报告
```

### 后续 app 层会用到的模式（不在本任务范围）

```
键盘 task → keyboard_event_t → 队列 → hid task
  → 查 keymap 转键码 → hid_keyboard_report(modifier, keycode)
```

## Technical Notes

- 现有文件: `components/hid/hid_device.c`, `components/hid/include/hid_device.h`, `main/app/hid_app.c`
- 参考文件: `esp-iot-solution-reference/examples/usb/device/usb_hid_device/main/tinyusb_hid.*`
- ESP-IDF TinyUSB 文档: 需 menuconfig 开启 `CONFIG_TINYUSB_ENABLED`
- 标准 boot keyboard report: 8 字节 (1 modifier + 1 reserved + 6 keycode)
