# SmartKB 工程框架搭建 + 底层驱动开发

## Goal

创建 SmartKB 智能键盘的 ESP-IDF FreeRTOS 工程框架，搭建可扩展的底层驱动架构。用户负责软件开发（无 ESP32 基础），硬件由队友并行推进。最终交付 `idf.py build` 零错误通过的固件工程骨架。

## What I already know

* ESP-IDF **v5.5.2** 已安装（Windows 11 + VS Code + ESP-IDF 扩展）
* 目标芯片：**ESP32-S3**（ESP32-S3-DevKitC-1）
* 工程路径：`D:\a_colleage\smatrkeyboard`
* 硬件方案：**68 键键盘** + 右上角 **OLED 显示屏** + **MPU6050** + 蜂鸣器
* 硬件由队友负责（引脚未定、矩阵排布未定），用户专注软件
* 用户无 ESP32 开发基础，I2C/USB/FreeRTOS 等概念需要边做边解释
* 接口确认：**单个 USB 口**（12pin，供电+通信一根线）
* components 组件化拆分方案沿用上期 PRD 决策

## 7 个 FreeRTOS 任务

| # | 任务名 | 功能 | 通信接口 | 优先级 |
|---|--------|------|----------|--------|
| 1 | `task_keyboard` | N×M GPIO 矩阵扫描 + 消抖 | GPIO | 高 |
| 2 | `task_display` | SSD1306 OLED 显示 | I2C0 (0x3C) | 中 |
| 3 | `task_pose` | MPU6050 姿态检测 | I2C0 (0x68) | 中 |
| 4 | `task_hid` | USB HID 键盘模拟 (TinyUSB) | USB OTG | 高 |
| 5 | `task_buzzer` | 蜂鸣器 PWM 驱动 | GPIO + LEDC | 低 |
| 6 | `task_wifi` | WiFi + MQTT 数据上云 | ESP32-S3 内置 WiFi | 低 |
| 7 | `task_stats` | WPM 统计 + NVS 持久化 | NVS | 中 |

## Requirements

* 工程从 ESP-IDF example 拷贝或手动创建（v5.x 无 `create-project`）
* components 组件化拆分，每个模块一个 component，自带 CMakeLists.txt
* `config.h` 集中管理所有硬件参数（引脚、矩阵、I2C 地址），引脚未定用占位宏
* 7 个 FreeRTOS 任务 stub 就位，任务间通过 Queue 通信
* 所有参数在 `config.h` 中可配，硬件确定后只改一个文件
* `idf.py build` 零错误零警告
* 用户能理解每个模块的基本原理（边写边讲）

## Acceptance Criteria

* [ ] 工程目录结构清晰，按 components 拆分
* [ ] `idf.py set-target esp32s3` 成功
* [ ] `idf.py build` 零错误零警告
* [ ] `config.h` 包含所有可配参数（ROW_NUM, COL_NUM, GPIO 引脚, I2C 地址）
* [ ] 7 个 FreeRTOS 任务 stub 启动并各自打印初始化日志
* [ ] 各模块头文件声明完整（API 清晰）

## Definition of Done

* 工程 push 到仓库
* 队友 pull 后能直接 `idf.py build` 通过
* 引脚确定后只需改 `config.h` 即可适配

## Decision (ADR-lite)

**Context**: 工程目录结构选型
**Decision**: 方案 B — components 组件化拆分，每个模块一个 component
**Consequences**: 模块隔离清晰，符合 ESP-IDF 组件化思想；初期目录稍多但可接受

**Context**: 引脚、矩阵未定
**Decision**: `config.h` 占位宏方案，所有硬件参数集中管理
**Consequences**: 硬件确定后只改一个文件，代码零改动

## Out of Scope

* 各模块完整功能实现（仅骨架/stub + API 声明）
* 硬件实机调试（硬件未到）
* USB HID 实际枚举（TinyUSB component 仅声明依赖）
* MQTT 实际连接（仅预留接口）
* 矩阵按键映射（键位布局表）

## Technical Notes

* 参考：archive/2026-05/05-14-setup-dev-env/prd.md
* ESP-IDF v5.x 从 example 拷贝或手动创建工程
* I2C 是 ESP32-S3 内置外设，不需要额外硬件模块
* I2C0 总线：OLED (0x3C) + MPU6050 (0x68)，地址不冲突
* ESP-IDF v5.x 使用新 I2C API (`i2c_master_*`)
* NVS 分区用于统计数据持久化
