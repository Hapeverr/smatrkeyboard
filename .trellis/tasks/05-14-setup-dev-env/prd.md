# 开发环境搭建 + ESP-IDF 工程骨架

## Goal

在 Windows 11 上安装 ESP-IDF v5.5.2 开发环境，创建 SmartKB 的 FreeRTOS 多任务工程骨架，确保 `idf.py build` 零错误通过。硬件采购由队友并行推进。

## What I already know

* 竞赛官方指定 ESP-IDF **v5.5.2**（乐鑫 PDF 第16页）
* 目标芯片：**ESP32-S3**（ESP32-S3-DevKitC-1）
* 安装方式：**EIM (Espressif Installation Manager)**，支持 GUI 和 CLI
* IDE：**VS Code + ESP-IDF 扩展**
* 工程路径不得含空格（ESP-IDF 硬约束）
* 项目根目录：`D:\a_colleage\smatrkeyboard`
* 研究资料：`research/esp-idf-setup.md`（含完整安装步骤、常用命令、VS Code 集成指南）
* 当前 ESP-IDF 最新稳定版是 v6.0.1，但赛题指定 v5.5.2，按赛题来
* P0+P1 共 7 个功能模块，对应 7 个 FreeRTOS 任务

## 7 个 FreeRTOS 任务规划

| # | 任务名 | 功能 | 优先级 | 来源 |
|---|--------|------|--------|------|
| 1 | `task_keyboard` | 4×4 GPIO 矩阵扫描 + 状态机消抖 | 高 | P0 |
| 2 | `task_stats` | 滑动窗口 WPM 计算 + NVS 持久化 | 中 | P0 |
| 3 | `task_display` | SSD1306 OLED 显示 + 4 页切换 | 中 | P0 |
| 4 | `task_hid` | USB HID 键盘模拟 (TinyUSB) | 高 | P0 |
| 5 | `task_pose` | MPU6050 姿态检测（互补滤波） | 中 | P1 |
| 6 | `task_alert` | 蜂鸣器报警（LEDC PWM） | 低 | P1 |
| 7 | `task_cloud` | WiFi + MQTT 数据上云 | 低 | P1 |

## Requirements

* ESP-IDF v5.5.2 在 Windows 上成功安装并可编译示例工程
* VS Code ESP-IDF 扩展正常工作
* SmartKB 工程骨架创建完成，目录结构清晰
* 7 个 FreeRTOS 任务 stub 就位，任务间通过 Queue 通信
* `config.h` 集中管理硬件引脚、矩阵规模、I2C 地址等可配参数
* `CMakeLists.txt` 正确组织源文件，`idf.py build` 零错误
* 工程结构预留后续模块接口（`keyboard.h`, `stats.h`, `display.h` 等头文件）

## Acceptance Criteria

* [ ] ESP-IDF v5.5.2 安装完成，`idf.py --version` 输出版本号
* [ ] VS Code 中 ESP-IDF 扩展能识别已安装的 IDF
* [ ] `idf.py set-target esp32s3` 成功
* [ ] `idf.py build` 零错误零警告
* [ ] 7 个 FreeRTOS 任务 stub 均已创建，各自打印初始化日志
* [ ] `config.h` 包含所有可配参数（引脚、矩阵、I2C 地址等）
* [ ] 目录结构清晰，头文件声明完整

## Definition of Done

* ESP-IDF 环境可正常编译、烧录
* 工程骨架推送到当前仓库
* 队友拿到工程后能直接 `idf.py build` 通过

## Out of Scope

* 各模块具体功能实现（留给 Task 3-9）
* 硬件实机调试（硬件未到）
* USB HID 实际枚举（TinyUSB 组件集成在骨架阶段只做声明）
* MQTT 实际连接（仅预留接口）

## Technical Notes

* 安装参考：`archive/2026-05/05-14-smartkb-planning/research/esp-idf-setup.md`
* ESP-IDF v5.x 不支持 `idf.py create-project`（v6.0+ 才有），需从 example 拷贝或手动创建
* I2C0 共享：OLED (0x3C) + MPU6050 (0x68)，地址不冲突
* 使用 ESP-IDF v5.x 新 I2C API (`i2c_master_*`)
* NVS 分区用于统计数据持久化
* 矩阵规模在 `config.h` 中通过 `ROW_NUM × COL_NUM` 可配

## Decision (ADR-lite)

**Context**: 工程目录结构选型
**Decision**: 方案 B — components 组件化拆分，每个模块一个 component
**Consequences**: 模块隔离清晰，符合 ESP-IDF 组件化思想，后续多人协作不冲突；初期目录稍多但可接受

## Open Questions

* 是否需要 CI（GitHub Actions 编译检查）？
