# Journal - hapever (Part 1)

> AI development session journal
> Started: 2026-05-14

---



## Session 1: 智键AIoT智能键盘 - 方案整理与确定

**Date**: 2026-05-14
**Task**: 智键AIoT智能键盘 - 方案整理与确定
**Branch**: `master`

### Summary

完成项目需求头脑风暴：阅读方案文档v4.0和官方赛题PDF，确认ESP-IDF v5.5.2、VS Code、N×M可配矩阵、USB HID等8项核心决策，编写完整PRD并拆分为10个独立Task。纠正ESP-IDF版本(v6→v5.5.2)，发现开发板报销和云端AI免费资源。

### Main Changes

(Add details)

### Git Commits

(No commits - planning session)

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 2: SmartKB 固件工程骨架搭建 + CMake/ESP-IDF 学习

**Date**: 2026-05-28
**Task**: SmartKB 固件工程骨架搭建 + CMake/ESP-IDF 学习
**Branch**: `master`

### Summary

完成 SmartKB ESP32-S3 固件工程骨架搭建（7 个 FreeRTOS task stub、components 组件化架构、config.h 集中参数管理），修复 GPIO_NUM_41/42/40 无效引脚和 config.h include 路径问题，配通 VS Code IntelliSense。向用户逐层解释 CMakeLists.txt 编译链路和 ESP-IDF include 文件查找机制。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `e3f20aa` | (see git log) |
| `8ff5995` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 3: SmartKB 项目结构重构 — device/app 双层分层命名

**Date**: 2026-05-30
**Task**: SmartKB 项目结构重构 — device/app 双层分层命名
**Branch**: `master`

### Summary

将 7 个模块从单文件组件重构为 device/app 双层架构：device 层 (_device.c/h) 负责纯硬件初始化，app 层 (main/app/_app.c/h) 负责 FreeRTOS 任务函数。更新全部 8 个 CMakeLists.txt，修复 VS Code IntelliSense 配置，idf.py build 零错误通过。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `801a807` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 4: 学习 scheduler.c — vSchedInit 逐行讲解

**Date**: 2026-06-01
**Task**: smartkb-scheduler-framework（学习模式）
**Branch**: `master`

### Summary

进入教学模式，逐行学习了 `components/scheduler/scheduler.c` 的 `vSchedInit()` 函数。重点讲解了 QueueHandle_t 映射表（queueSlots 数组 + C99 指定初始化器）、`*queueSlots[i] = qh` 的解引用赋值原理、函数指针 pfnInit 的调用机制。用户对 `vSchedInit` 半懂，`vSchedStart` 尚未开始学习。

### Main Changes

（无代码变更 — 纯学习）

### Git Commits

（无提交）

### Testing

（无）

### Status

[→] **进行中** — 学习模式，当前进度：vSchedInit 学完，vSchedStart 未开始

### Next Steps

- 复习 vSchedInit 中 queueSlots 映射表（`*queueSlots[i] = qh`）
- 继续学习 `vSchedStart()` 函数
- 讲解 FreeRTOS xTaskCreate 各参数含义


## Session 5: 学习 scheduler 框架 — 逐段讲解 vSchedStart/xTaskCreate/task_table + 任务归档

**Date**: 2026-06-04
**Task**: 学习 scheduler 框架 — 逐段讲解 vSchedStart/xTaskCreate/task_table + 任务归档
**Branch**: `master`

### Summary

教学模式逐段学习：vSchedStart 骨架、xTaskCreate 6个参数（函数/名称/栈/篮子/优先级/句柄）、(void *)&s_stCtx 打包传参与强转还原、task_table.c/h 配置表全览（TASK_IDX枚举/taskTable/queueTable）、FreeRTOS xTaskCreate vs STM32 while(1)对比。用户确认全部理解后归档任务。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `010d10c` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 6: 键盘按键驱动搭建 — 6×16 矩阵扫描 device 层

**Date**: 2026-06-05
**Task**: 键盘按键驱动搭建 — 6×16 矩阵扫描 device 层
**Branch**: `master`

### Summary

完成键盘按键驱动 device 层：矩阵参数从 8×9 改为 6×16，实现 keyboard_init/keyboard_scan/keyboard_get_events API，逐行扫描 + STM32 同款 XOR 三连检测 key_down/key_up，5ms 间隔自带消抖，修 scheduler CMakeLists esp_log→log。用户表示先自行学习代码。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `611267a` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 7: 学习键盘驱动代码 — 逐段讲解 keyboard_device

**Date**: 2026-06-05
**Task**: 学习键盘驱动代码 — 逐段讲解 keyboard_device
**Branch**: `master`

### Summary

教学模式逐段学习 keyboard_device.c：头文件数据结构 → GPIO 初始化（推挽输出/输入上拉/1ULL 64位掩码）→ 逐行扫描 Phase 1 → XOR 三连变化检测 Phase 2 → keyboard_get_events 事件获取。用户全程提问互动，学完后添加逐行注释。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `40568af` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 8: HID 键盘驱动尝试（未完成）

**Date**: 2026-06-09
**Task**: smartkb-hid-driver
**Branch**: `master`

### Summary

尝试实现 USB HID 键盘 device 层驱动。完成需求分析与 PRD，但 TinyUSB 组件集成遇阻后代码全部回退。核心收获：ESP-IDF v5.5.4 的正确方式是托管组件 `espressif/tinyusb (>=0.17.0)`。

### Main Changes

（代码全部回退到初始状态，无净变更）

### Git Commits

（无提交）

### Status

[-] **未完成** — 已回退，留待下次

### Next Steps

- 确认 `espressif/tinyusb` 能从组件注册表下载
- 若不能：从有网的机器拷贝 `managed_components/espressif__tinyusb/`
- 参考工程：`esp-iot-solution-reference/examples/usb/device/usb_hid_device/`


## Session 9: HID 驱动实现成功 + 学习模式（进行中）

**Date**: 2026-06-10
**Task**: smartkb-hid-driver
**Branch**: `master`

### Summary

自写 TinyUSB HID 键盘 device 层驱动，6 个文件，`idf.py build` 零错误通过。踩坑：TinyUSB 是托管组件非内置、`tusb_config.h` 需全局 include path、HID API 需单独 include `class/hid/hid_device.h`。开始逐行教学模式学习代码。

### Main Changes

7 个文件变更（4 新建 + 2 修改 + 1 删除后重建）：
- `CMakeLists.txt`（根）：+1 行 `include_directories(components/hid)`
- `main/idf_component.yml`：新建，声明 `espressif/tinyusb >=0.17.0`
- `components/hid/tusb_config.h`：新建，TinyUSB 设备配置
- `components/hid/usb_descriptors.h`：新建，4 个描述符回调声明
- `components/hid/usb_descriptors.c`：新建，5 层 USB 描述符定义
- `components/hid/include/hid_device.h`：修改，加 `hid_keyboard_report()`
- `components/hid/hid_device.c`：重写，TinyUSB 初始化 + 报告发送 + 3 个回调
- `components/hid/CMakeLists.txt`：修改，加 `espressif__tinyusb` + `log`

### Git Commits

（未提交）

### Learning Progress

**已学完：**
- ① `tusb_config.h` — TinyUSB 全局配置开关
- ⑤ `include/hid_device.h` — 公开 API 声明
- ⑥ `hid_device.c` — `hid_init()` + `hid_keyboard_report()` 逐行讲解
- ⑥ `hid_device.c` — 三个回调函数（report_complete_cb / get_report / set_report）
  - 回调机制：weak/strong 符号覆盖、TinyUSB `usbd.c:1144` 处调用咱的回调
  - 类比串口中断 ISR，同名函数 = 回调入口
- ③ `usb_descriptors.h` — 4 个描述符回调声明概览
- ④ `usb_descriptors.c` — ① 设备描述符（18 字节逐字段讲解）
- ④ `usb_descriptors.c` — ② 配置描述符（9 字节逐字段讲解 + 34 字节构成）

**未学：**
- ④ `usb_descriptors.c` — 接口描述符（9 字节）
- ④ `usb_descriptors.c` — HID 类描述符（9 字节）
- ④ `usb_descriptors.c` — 端点描述符（7 字节）
- ④ `usb_descriptors.c` — HID 报告描述符（TUD_HID_REPORT_DESC_KEYBOARD 宏）
- ④ `usb_descriptors.c` — 字符串描述符（4 组 UTF-16LE）
- ④ `usb_descriptors.c` — 4 个描述符回调函数实现
- ② `CMakeLists.txt` — 编译接线

### Status

[→] **进行中** — 学习模式，当前进度：描述符 ①② 学完，接口/HID/端点/字符串描述符 + 回调实现 + CMake 未开始

### Notes

- 用户要求：全部学完后，根据学习情况给代码写中文注释

### Next Steps

- 继续 ④ 接口描述符（9 字节 — HID Class/Protocol 核心识别码）
- 然后 HID 类描述符 → 端点描述符 → 报告描述符 → 字符串 → 回调实现


## Session 8: 学习 USB HID 描述符并写中文注释固化理解

**Date**: 2026-06-15
**Task**: 学习 USB HID 描述符并写中文注释固化理解
**Branch**: `master`

### Summary

继续 HID 驱动学习：接口描述符(0x03/0x01/0x01三元组)、HID类描述符(目录索引)、端点描述符(IN中断10ms)、报告描述符(TUD_HID_REPORT_DESC_KEYBOARD宏展开)、字符串描述符(UTF-16LE+USB_STR_HEADER)、回调实现。全部学完后给5个文件写中文注释，新建firmware层spec固化TinyUSB HID约定。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `2f18855` | (see git log) |
| `5b0a8f4` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 9: Codex 项目交接审查与构建修复

**Date**: 2026-06-15
**Task**: Codex 项目交接审查与构建修复
**Branch**: `master`

### Summary

完成 Codex 首次接手交接审查，记录 SmartKB 架构优缺点和后续优化路线；增强 scheduler/task/queue 配置 fail-fast 检查并固化到 backend quality spec；修复 app stub 未使用 ctx 警告；定位 ESP-IDF 环境路径问题并找到 Codex shell 可用构建方式，idf.py build 已通过生成 smartkb.bin。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `be378d0` | (see git log) |
| `74008a6` | (see git log) |
| `983a721` | (see git log) |
| `0b1f3aa` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 10: SmartKB app总头文件与键盘/HID健壮性优化

**Date**: 2026-06-15
**Task**: SmartKB app总头文件与键盘/HID健壮性优化
**Branch**: `master`

### Summary

完成 keyboard/hid/CMake 方向优化任务：新增 main/bsp_system.h 作为 app 层总头文件入口，app 源文件保持只 include 自身头文件，app 头统一 include bsp_system.h，保留 FreeRTOS queue 作为 app 间通信边界；优化 keyboard_scan 事件缓冲溢出处理并为 keyboard_get_events/hid_keyboard_report 增加空指针 fail-fast；更新 backend spec 固化 app aggregate include 约定；git diff --check 和 idf.py build 均通过，生成 build/smartkb.bin。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `23265c1` | (see git log) |
| `556fd75` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 11: SmartKB 键盘-HID Proteus调试交接与任务归档

**Date**: 2026-06-15
**Task**: SmartKB 键盘-HID Proteus调试交接与任务归档
**Branch**: `master`

### Summary

接收 Claude Code 交接：为 keyboard_app/hid_app/keymap 增加中文教学注释、Proteus UART 调试日志和 keycode_name 调试辅助；修正新增注释中的箭头坐标说明与注释预处理警告；git diff --check 和 idf.py build 均通过，生成 build/smartkb.bin；归档 minimal-keyboard-mvp 任务。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `a5aaa9e` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 12: I2C0 shared bus and SSD1309 OLED wrap-up

**Date**: 2026-06-16
**Task**: I2C0 shared bus and SSD1309 OLED wrap-up
**Branch**: `master`

### Summary

Completed portrait OLED display app output, documented display printf and 8x16 portrait text contract, added I2C/pose teaching notes, and recorded the second OLED handoff.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `269518f` | (see git log) |
| `d97e03d` | (see git log) |
| `249edba` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 13: MPU6050 驱动中文注释 — 学习固化

**Date**: 2026-06-16
**Task**: MPU6050 驱动中文注释 — 学习固化
**Branch**: `master`

### Summary

完成 pose_device.h / pose_device.c / pose_app.c / display_app.c 四个文件的中文注释，覆盖 I2C 句柄陷阱、14 字节连续读取、atan2f 角度计算、FreeRTOS 队列生产消费模式。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `4acdcf2` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 14: Buzzer driver alarm command support

**Date**: 2026-06-17
**Task**: Buzzer driver alarm command support
**Branch**: `master`

### Summary

Finished SmartKB buzzer support as a silent-by-default alarm primitive: added LEDC start/stop APIs, buzzer command payload and queue, scheduler wiring, firmware buzzer spec, and task PRD. Verified git diff --check and idf.py build.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `1bdcbbe` | (see git log) |
| `f94a240` | (see git log) |
| `d5083e0` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 15: WiFi foundation module

**Date**: 2026-06-17
**Task**: WiFi foundation module
**Branch**: `master`

### Summary

Finished SmartKB WiFi foundation: added STA connection state tracking, retry/failure handling, queryable WiFi state, English OLED status reporting, and documented the WiFi IoT readiness contract. Verified git diff --check and idf.py build.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `cdc908d` | (see git log) |
| `0f27d32` | (see git log) |
| `c810873` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 16: RGB LED driver module

**Date**: 2026-06-17
**Task**: RGB LED driver module
**Branch**: `master`

### Summary

Implemented WS2812B RGB LED support on IO47 with led_strip RMT backend, RGB device APIs, app command queue, solid/blink/breath effects, scheduler wiring, and firmware RGB conventions. Verified git diff --check and idf.py build.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `0e77777` | (see git log) |
| `31dc047` | (see git log) |
| `66707bb` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 17: 学习三个新驱动API — buzzer/wifi/rgb

**Date**: 2026-06-17
**Task**: 学习三个新驱动API — buzzer/wifi/rgb
**Branch**: `master`

### Summary

学习 buzzer/wifi/rgb 三个驱动模块的公开 API 和使用方法（不深入底层），学完后给 6 个头文件补中文注释，idf.py build 零错误通过。记录 ESP-IDF 编译方法到 memory。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `4088953` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 18: Complete local custom keyboard loop

**Date**: 2026-06-18
**Task**: Complete local custom keyboard loop
**Branch**: `master`

### Summary

Implemented the local custom-keyboard closure: Fn action layer with macro extension points, keyboard event fan-out to HID/stats/OLED, WPM/key stats with NVS persistence, OLED keyboard-first status, RGB feedback, and firmware spec documentation.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `77983f6` | (see git log) |
| `6d70edd` | (see git log) |
| `240d7c0` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 19: 学习任务间通信方式 + pose 蜂鸣器告警实战

**Date**: 2026-06-18
**Task**: 学习任务间通信方式 + pose 蜂鸣器告警实战
**Branch**: `master`

### Summary

系统学习 SmartKB 全部 8 个 task 间的 7 条队列通信模式：keyboard 扇出、pose 单发、display drain 多队列消费、hid 阻塞消费+命令生产、stats 同步读。在此基础上实战：pose_app 新增倾斜异常检测 + 蜂鸣器告警，带 3 秒冷却机制，盘活原来无人使用的 buzzer 队列。idf.py build 零错误通过。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `4aab274` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 20: GitHub协作环境搭建 + 团队手册编写

**Date**: 2026-06-25
**Task**: GitHub协作环境搭建 + 团队手册编写
**Branch**: `main`

### Summary

创建GitHub私有仓库Hapeverr/smatrkeyboard，修复.gitignore脱管settings.local.json，编写README.md队友手册和docs/OWNER_GUIDE.md管理员手册，推送全部代码。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `f2b6821` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 21: Fn动作回调重构 + RGB颜色/亮度/效果控制

**Date**: 2026-06-25
**Task**: Fn动作回调重构 + RGB颜色/亮度/效果控制
**Branch**: `feat-keyboard-optimization`

### Summary

将hid_app.c中smartkb_action_t枚举+switch分发重构为函数指针回调表，新增Fn+4颜色轮换(8色)、Fn+F11/F12亮度10档调节、Fn+8效果循环(solid/blink/breath/off)，新增动作只需写回调+绑定条目。idf.py build零错误通过。

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `5997e13` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 22: SmartKB AI Cloud Development — 6 modules + PC App

**Date**: 2026-06-25
**Task**: SmartKB AI Cloud Development — 6 modules + PC App
**Branch**: `feat-keyboard-optimization`

### Summary

Implemented AI cloud features: USB CDC composite device, CDC protocol layer with command routing, AI client with DeepSeek API, clipboard translation (Fn+C), keyboard translation mode (Fn+T), PC desktop app (FastAPI+pystray+pyserial), and updated all firmware specs with new conventions.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `c31131f` | (see git log) |
| `8200941` | (see git log) |
| `190bae2` | (see git log) |
| `5238810` | (see git log) |
| `b1cd01e` | (see git log) |
| `0cd7477` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 23: WiFi config auto reboot

**Date**: 2026-06-26
**Task**: WiFi config auto reboot
**Branch**: `feat-keyboard-optimization`

### Summary

Implemented automatic soft reboot after successful WiFi SSID/password CFG saves so NVS-backed credentials take effect on the next boot. Added the missing nvs_flash dependency to the WiFi component, documented the WiFi/CDC reboot contract, and verified git diff --check plus idf.py build.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `ece0b62` | (see git log) |
| `df940c0` | (see git log) |
| `30d0494` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 24: VibeCoding Prompt Shortcuts

**Date**: 2026-06-26
**Task**: VibeCoding Prompt Shortcuts
**Branch**: `feat-keyboard-optimization`

### Summary

Implemented three configurable VibeCoding prompt shortcuts: firmware Fn actions send PROMPT slot commands, PC App stores and pastes long UTF-8 prompts without auto-enter, and CDC/keyboard specs were updated.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `366d833` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 25: Final audit cleanup

**Date**: 2026-06-26
**Task**: Final audit cleanup
**Branch**: `feat-keyboard-optimization`

### Summary

Fixed final audit cleanup items: CDC CLIP timeout, WiFi STATE reporting, HID debug default, PC prompt save consistency, and CDC protocol spec sync. Verified git diff check, PC App py_compile and smoke, WiFi API ownership search, and ESP-IDF build.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `3e4e4be` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 26: WebUI dashboard redesign and PC App packaging

**Date**: 2026-06-26
**Task**: WebUI dashboard redesign and PC App packaging
**Branch**: `feat-keyboard-optimization`

### Summary

Redesigned the SmartKB PC App WebUI as a soft watercolor dashboard, bundled static image/icon assets, mounted FastAPI static assets, updated PyInstaller packaging with custom exe icon, generated a local shareable Windows executable, and documented the PC App static asset convention.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `14a08ce` | (see git log) |
| `7321031` | (see git log) |
| `0f45008` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 27: OLED debug: fix display init, font, layout, and translate status

**Date**: 2026-06-27
**Task**: OLED debug: fix display init, font, layout, and translate status
**Branch**: `main`

### Summary

Fixed SSD1309 OLED not lighting up (missing DISP_ON), changed font from 8x16 to 8x12, switched to black-background white-text, unified display layout to single 5-line screen (lines 5-9), simplified translate_app to status-only display on line 0, fixed CLIP status messages overwriting WiFi line, removed keyboard capture during translate mode.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `c193dc5` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 28: Native USB CDC port separation

**Date**: 2026-06-27
**Task**: Native USB CDC port separation
**Branch**: `fix-rgb-led`

### Summary

Fixed ESP32-S3 native USB HID+CDC enumeration so the Type-C port exposes the SmartKB CDC interface for PC App communication while UART0 USB-TTL remains available for flashing and logs. Archived the PC ESP32 communication port separation task.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `94b94c9` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 29: RGB LED: unify Fn+WebUI path, NVS persistence, remap shortcuts

**Date**: 2026-06-27
**Task**: RGB LED: unify Fn+WebUI path, NVS persistence, remap shortcuts
**Branch**: `fix-rgb-led`

### Summary

Removed Fn indicator that overrode user color; rewrote CDC route_rgb_command to delegate to fn_actions shared state; added NVS persistence for color/brightness/effect; remapped brightness to Fn+/- ; default first-boot pink 20%

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `6874367` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete

## Session 30: Clipboard Translation Debug Progress

**Date**: 2026-06-27
**Task**: clipboard-translation-debug
**Branch**: fix-rgb-led

### Summary

Continued debugging the SmartKB clipboard translation flow. The pipeline progressed from resets / TLS failures to receiving an AI translation result, but the result content is still incorrect and needs follow-up.

### Progress

- Moved clipboard translation toward the agreed MVP: Fn+T/Fn+C request PC clipboard, firmware sends text to AI, OLED shows short status, translated result returns to the PC clipboard path only.
- Kept translated output out of HID typing / auto-paste.
- Moved slow CDC/OLED work out of Fn callback paths.
- Fixed AI task stack pressure by using heap buffers for large AI request/response data and increasing AI stack.
- Fixed HTTPS setup by attaching ESP-IDF certificate bundle in ai_client.
- Switched to ESP-IDF large single-app partition after TLS certificate bundle pushed firmware over the 1MB factory partition.
- Reduced keyboard row settle busy wait after watchdog backtrace pointed at keyboard_scan -> esp_rom_delay_us.
- Reduced false CLIP timeout risk by removing PC App post-connect read delay and extending firmware CLIP timeout.
- Added WiFi disconnect reason logging for tomorrow's WiFi failure diagnosis.

### Current Status

In progress. User tested late at night and reported that translation now returns a result, but the translation result is wrong. Do not archive yet.

### Next Steps

- Inspect exact clipboard text sent from PC App as OK:<text>.
- Inspect JSON body / prompt created by build_request_json().
- Verify detect_language() and from/to language mapping in ai_app.c.
- Check whether response content is truncated or sanitized incorrectly before CDC AI:<text>.
- Use the next `wifi: disconnected reason=<n>` log to diagnose WiFi connection failure.
- Keep Claude Code's WebUI work separate, especially pc_app/static/index.html.

### Testing

- py_compile for pc_app/main.py passed after reducing PC App changes to translation minimum.
- Incremental git diff --check checks passed for touched files.
- User reported firmware compile success after partition adjustment and runtime progress to AI response.

### Status

[→] In progress - continue tomorrow.


## Session 30: Clipboard translation and WebUI wrap-up

**Date**: 2026-06-28
**Task**: Clipboard translation and WebUI wrap-up
**Branch**: `main`

### Summary

Completed clipboard translation flow, fixed DeepSeek endpoint/auth/TLS handling, returned AI results to PC clipboard, finalized WebUI config feedback, and added administrator manual.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `ed74aa2` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 31: Keymap physical key alignment

**Date**: 2026-06-28
**Task**: Keymap physical key alignment
**Branch**: `main`

### Summary

Aligned tested physical keymap positions for F-row, Right Shift, Space, Up, and Right Win after Keyboard Test Utility validation.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `1f1fa76` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 32: MPU6050 posture detection tuning

**Date**: 2026-06-30
**Task**: MPU6050 posture detection tuning
**Branch**: `main`

### Summary

Diagnosed MPU6050 address bring-up as board-side hardware failure, added gated I2C scan diagnostics, tuned posture detection for backside-mounted MPU6050 with 15 degree tilt threshold and queue draining, and fixed keyboard scan WDT by ensuring a nonzero FreeRTOS delay.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `cb20ac9` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete


## Session 33: SmartKB AI shortcuts and WebUI final polish

**Date**: 2026-07-05
**Task**: SmartKB AI shortcuts and WebUI final polish
**Branch**: `webui-final-polish`

### Summary

Implemented board-side AI actions including chat, summarize, translate, and explain-code shortcuts; updated WebUI shortcut maps, heatmap, pose controls, and WiFi flow; fixed WiFi config reboot debounce and robust CDC/AI result streaming.

### Main Changes

(Add details)

### Git Commits

| Hash | Message |
|------|---------|
| `e1d320c` | (see git log) |

### Testing

- [OK] (Add test results)

### Status

[OK] **Completed**

### Next Steps

- None - task complete
