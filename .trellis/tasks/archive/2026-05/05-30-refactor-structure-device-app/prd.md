# 项目文件结构重构 — device/app 分层命名

## Goal

将 SmartKB 固件工程从单文件组件模式重构为 **device/app 双层架构**，统一命名规范，提升模块清晰度和可维护性。

## Decision (ADR-lite)

**Context**: 每个组件文件职责混杂，`_init()` 和 `task_*()` 放在同一个 .c 里，不符合分层原则。
**Decision**: 方案 A — Device 层纯硬件驱动，App 层 FreeRTOS 任务。`_device.c` 只放 `_init()`，`_app.c` 放 `task_*()`。设备层不感知 FreeRTOS，应用层不碰寄存器。
**Consequences**: 模块边界清晰，以后换 MCU 只换 device 层；文件数量翻倍（从 14 个变为 28 个），但每个文件更短更聚焦。

## Requirements

### 目录结构（目标）

```
smartkb/
├── CMakeLists.txt
├── sdkconfig
├── components/
│   ├── keyboard/
│   │   ├── CMakeLists.txt
│   │   ├── keyboard_device.c          # ← 原 keyboard.c 的 keyboard_init()
│   │   └── include/
│   │       └── keyboard_device.h
│   ├── display/
│   │   ├── CMakeLists.txt
│   │   ├── display_device.c           # ← 原 display.c 的 display_init()
│   │   └── include/
│   │       └── display_device.h
│   ├── pose/
│   │   ├── CMakeLists.txt
│   │   ├── pose_device.c
│   │   └── include/
│   │       └── pose_device.h
│   ├── hid/
│   │   ├── CMakeLists.txt
│   │   ├── hid_device.c
│   │   └── include/
│   │       └── hid_device.h
│   ├── buzzer/
│   │   ├── CMakeLists.txt
│   │   ├── buzzer_device.c
│   │   └── include/
│   │       └── buzzer_device.h
│   ├── wifi/
│   │   ├── CMakeLists.txt
│   │   ├── wifi_device.c
│   │   └── include/
│   │       └── wifi_device.h
│   └── stats/
│       ├── CMakeLists.txt
│       ├── stats_device.c
│       └── include/
│           └── stats_device.h
├── main/
│   ├── CMakeLists.txt
│   ├── main.c
│   ├── config.h
│   └── app/
│       ├── keyboard_app.c             # ← 原 keyboard.c 的 task_keyboard()
│       ├── keyboard_app.h
│       ├── display_app.c
│       ├── display_app.h
│       ├── pose_app.c
│       ├── pose_app.h
│       ├── hid_app.c
│       ├── hid_app.h
│       ├── buzzer_app.c
│       ├── buzzer_app.h
│       ├── wifi_app.c
│       ├── wifi_app.h
│       ├── stats_app.c
│       └── stats_app.h
└── build/
```

### 职责拆分

| 层 | 位置 | 内容 | 依赖 |
|----|------|------|------|
| **Device** | `components/<name>/` | `_init()` — 纯硬件初始化 | `config.h`, ESP-IDF driver |
| **App** | `main/app/` | `task_*()` — FreeRTOS 任务循环 | `config.h`, device headers, Queue |

### main.c 改动

- include 更新为 `*_device.h` + `*_app.h`
- 其余逻辑不变（框架初始化 → 创建 Queue → 调用 `_init()` → `xTaskCreate`）

### CMakeLists.txt 改动

**每个 component 的 CMakeLists.txt**:
- `SRCS` 从 `<name>.c` 改为 `<name>_device.c`
- `INCLUDE_DIRS` 从 `"."` 改为 `"include"`
- 保留 `target_include_directories(...)` 用于访问 `main/config.h`

**main/CMakeLists.txt**:
- `SRCS` 添加 `app/<name>_app.c`
- `INCLUDE_DIRS` 添加 `"app"`

## Acceptance Criteria

- [ ] 7 个 component 全部符合图片目录结构（device 源文件在组件根，头文件在 include/）
- [ ] 所有 device 文件命名为 `<name>_device.c/h`
- [ ] 所有 app 文件放入 `main/app/`，命名为 `<name>_app.c/h`
- [ ] 旧文件 `<name>.c` 和 `<name>.h` 已删除
- [ ] 所有 CMakeLists.txt 引用路径正确
- [ ] `idf.py build` 零错误零警告
- [ ] 不存在任何 Kconfig 文件

## Out of Scope

- 功能逻辑变更（仅结构调整 + 文件拆分）
- I2C0 总线共享优化（display/pose 各自创 bus handle 保留原样）
- managed_components 目录创建
- 新模块添加

## Technical Notes

- component CMakeLists 中 `target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)` 必须保留，否则 device 层找不到 `config.h`
- ESP-IDF `INCLUDE_DIRS "include"` 使 `components/<name>/include/` 作为 PUBLIC include path，`#include "keyboard_device.h"` 项目级可见
- main/CMakeLists 的 `INCLUDE_DIRS` 添加 `"app"` 后，`#include "keyboard_app.h"` 在 main 组件内可见
- main.c 需同时 include device 层（调 `_init()`）和 app 层（调 `task_*()`）
