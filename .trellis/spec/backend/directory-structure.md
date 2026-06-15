# Directory Structure

> SmartKB 固件工程的目录布局与命名规范（ESP-IDF + FreeRTOS）

---

## Overview

本项目采用 **device/app 双层架构**：
- **Device 层** (`components/`) — 纯硬件驱动，不感知 FreeRTOS
- **App 层** (`main/app/`) — FreeRTOS 任务函数，调用 device 层接口

---

## Directory Layout

```
smartkb/
├── CMakeLists.txt              # 顶层：EXTRA_COMPONENT_DIRS + project()
├── sdkconfig                   # ESP-IDF Kconfig 输出（menuconfig 生成）
├── components/                 # Device 层 — 每个外设一个 component
│   ├── scheduler/              #   基础设施：声明式任务调度器（非外设）
│   │   ├── CMakeLists.txt
│   │   ├── scheduler.c
│   │   └── include/
│   │       └── scheduler.h
│   └── <module>/
│       ├── CMakeLists.txt
│       ├── <module>_device.c   # 纯硬件初始化
│       └── include/
│           └── <module>_device.h
├── main/
│   ├── CMakeLists.txt
│   ├── main.c                  # app_main() 入口（~30行，仅框架初始化）
│   ├── config.h                # 全局唯一硬件配置 + stSchedCtxTdf + emSchedQueueIdTdf
│   ├── task_table.c            # 任务/队列声明式配置表（taskTable[] + queueTable[]）
│   ├── task_table.h            # 配置表 extern 声明
│   ├── bsp_system.h            # App-layer aggregate include; does NOT include *_app.h
│   └── app/                    # App 层 — FreeRTOS 任务
│       ├── <module>_app.c
│       └── <module>_app.h
└── build/                      # idf.py build 输出
```

---

## Module Organization

### 基础设施组件 (`components/scheduler/`)

| 内容 | 说明 |
|------|------|
| `scheduler.c` | 声明式调度器实现（`vSchedInit` / `vSchedStart` / `pstSchedGetCtx`） |
| `include/scheduler.h` | 公开 API + `stSchedTaskCfgTdf` / `stSchedQueueCfgTdf` 类型定义 |

**注意**：`scheduler` 不是外设驱动，不遵循 `_device` / `_app` 命名。它属于基础设施组件，被 `main.c` 直接调用。

### Device 层 (`components/<module>/`)

| 内容 | 说明 |
|------|------|
| `<module>_device.c` | 硬件初始化 `_init()` + GPIO 读写/扫描等硬件操作 |
| `include/<module>_device.h` | 头文件，声明 `_init()`、硬件读写 API、模块专属数据类型 |
| `CMakeLists.txt` | `idf_component_register()` |

**规则**：
- 每个外设一个 component（keyboard, display, pose, hid, buzzer, wifi, stats）
- Device 层**禁止**包含 FreeRTOS 任务函数（`xTaskCreate`、`vTaskDelay`、`xQueueSend` 等）
- Device 层**可以**包含 GPIO 读写、矩阵扫描、总线读写等纯硬件操作
- 模块专属数据类型（如 `keyboard_event_t`）定义在 device 头文件，不放 `config.h`
- Device 层**禁止**创建私有 Kconfig —— 全局配置统一在 `main/config.h`

### App 层 (`main/app/`)

| 内容 | 说明 |
|------|------|
| `<module>_app.c` | FreeRTOS 任务函数 `task_<module>()` |
| `<module>_app.h` | 头文件，声明 `task_<module>()` |
| `../bsp_system.h` | App-layer aggregate include for config, scheduler, FreeRTOS, logging, and device APIs |

**规则**：
- App 层负责任务循环、Queue 通信、业务编排
- App 层**禁止**直接操作硬件寄存器 —— 通过 device 层接口
- App `.c` files include only their own `<module>_app.h` by default.
- App `.h` files include `bsp_system.h`, which provides common project declarations.
- `bsp_system.h` must not include `*_app.h`; this avoids circular aggregation and keeps app-to-app behavior explicit.
- App-to-app communication goes through FreeRTOS queues in `stSchedCtxTdf`, not direct calls to other `task_*()` functions.

### 全局配置 (`main/config.h`)

所有硬件参数（引脚号、矩阵尺寸、I2C 地址、任务栈大小、优先级）集中在此文件。
硬件团队确定引脚后，**只需改这一个文件**。

---

## Naming Conventions

| 对象 | 命名规则 | 示例 |
|------|----------|------|
| Device 源文件 | `<module>_device.c` | `keyboard_device.c` |
| Device 头文件 | `include/<module>_device.h` | `include/keyboard_device.h` |
| App 源文件 | `<module>_app.c` | `keyboard_app.c` |
| App 头文件 | `<module>_app.h` | `keyboard_app.h` |
| 全局配置 | `config.h` | — |
| 初始化函数 | `<module>_init()` | `keyboard_init()` |
| 任务函数 | `task_<module>()` | `task_keyboard()` |
| Include guard | `SMARTKB_<MODULE>_<LAYER>_H` | `SMARTKB_KEYBOARD_DEVICE_H` |

---

## CMakeLists.txt 模板

### Component CMakeLists（device 层）

```cmake
idf_component_register(
    SRCS        "<module>_device.c"
    INCLUDE_DIRS "include"
    REQUIRES    driver       # 按需添加 esp_wifi / nvs_flash 等
)
# 让 component 能找到 main/config.h
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
```

### main CMakeLists

```cmake
idf_component_register(
    SRCS        "main.c"
                "app/<module>_app.c"   # 每个 app 模块一行
                ...
    INCLUDE_DIRS "."
                "app"                  # 让 main.c 找到 app 头文件
    REQUIRES    <module>               # 每个依赖的 component
                nvs_flash
                esp_netif
                esp_event
)
```

---

## Examples

参考项目内已完成的 7 个模块：
- `components/keyboard/` + `main/app/keyboard_app.c` — 键盘矩阵扫描
- `components/display/` + `main/app/display_app.c` — SSD1306 OLED
- `components/pose/` + `main/app/pose_app.c` — MPU6050 姿态
- `components/hid/` + `main/app/hid_app.c` — USB HID
- `components/buzzer/` + `main/app/buzzer_app.c` — 蜂鸣器 PWM
- `components/wifi/` + `main/app/wifi_app.c` — WiFi + MQTT
- `components/stats/` + `main/app/stats_app.c` — WPM 统计
