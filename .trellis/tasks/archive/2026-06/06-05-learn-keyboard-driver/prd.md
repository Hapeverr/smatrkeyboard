# 学习键盘驱动代码 — 逐段讲解 keyboard_device

> **⚠️ 当前状态 (2026-06-05)**：键盘驱动 device 层代码已写完并提交（`611267a`）。
> 这是用户的 **学习任务**，不是开发任务——正在逐模块阅读理解键盘驱动代码。
> **下次回来请直接进入"教学模式"**：询问学到哪了、接着逐段讲解代码。
> **不要派 implement/check sub-agent，不要重写任何代码文件。**

## Goal

逐段学习 `components/keyboard/` 下的键盘驱动 device 层代码，理解：
- 6×16 矩阵扫描原理
- GPIO 初始化和行列引脚配置
- 逐行扫描 + XOR 三连检测消抖算法
- keyboard_init / keyboard_scan / keyboard_get_events API 设计

## Learning Scope

### 核心文件

| 文件 | 内容 |
|------|------|
| `components/keyboard/include/keyboard_device.h` | 公开 API 和数据结构 |
| `components/keyboard/keyboard_device.c` | device 层实现（矩阵扫描逻辑） |
| `main/config.h` | 矩阵参数宏定义（行数/列数/引脚） |

### 学习方式

- **逐段讲解，一块一块来**
- 每次只讲一个函数或一个概念
- 用户可以随时打断提问
- 用 STM32 裸机对比帮助理解（用户熟悉 STM32 背景）

## Learning Units（按顺序）

1. **头文件概览** — 数据结构（`keyboard_event_t`、矩阵参数宏）和 API 声明
2. **keyboard_init()** — GPIO 初始化，行输出/列输入的配置思路
3. **keyboard_scan()** — 逐行扫描逻辑
4. **XOR 三连检测** — 消抖算法，key_down / key_up 判定
5. **keyboard_get_events()** — 事件获取接口
6. **整体串联** — 从 init → scan → get_events 的完整数据流

## Out of Scope

- app 层 `keyboard_app.c`（task 函数）
- 矩阵参数实际焊接验证（没硬件）
- USB HID 上报链路
