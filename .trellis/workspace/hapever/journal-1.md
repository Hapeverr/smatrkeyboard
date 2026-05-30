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
