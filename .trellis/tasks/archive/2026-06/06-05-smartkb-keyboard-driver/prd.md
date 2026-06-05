# brainstorm: 键盘按键驱动搭建

## Goal

为 SmartKB 实现键盘矩阵扫描驱动（6×16），放在 device 层。app 层的 task 循环留给后续的逻辑应用开发。

## Decision (ADR-lite)

| 决策 | 选择 | 理由 |
|------|------|------|
| 扫描归属 | **device 层** (`keyboard_device.c`) | 扫描 = 读 GPIO，是硬件操作。app 层后续放逻辑应用 |
| 扫描方式 | 逐行拉低，读 16 列 → `uint16_t key_val[6]` | 最简单直观，跟 STM32 同款思路 |
| 消抖 | 5ms 间隔自带消抖（app 层 task 控制调用频率） | 与 STM32 10ms 同理，不需要计数器 |
| key_down/key_up | 复用 STM32 XOR 位运算 | 用户已熟悉 |
| 矩阵 | **6 行 × 16 列** | 接近真实键盘（96 键） |
| 内存 | 全静态，零 malloc | 简单 + 可预测 |

## Requirements

### keyboard_device.h — 对外 API

```c
void keyboard_init(void);
void keyboard_scan(void);                    // 一次全矩阵扫描 + 检测变化
uint8_t keyboard_get_events(keyboard_event_t *events, uint8_t max_events);  // 取出本轮检测到的事件
```

### keyboard_device.c — 实现

1. `keyboard_init()` — 6 行输出 + 16 列输入（上拉）GPIO 初始化
2. `keyboard_scan()` — 逐行拉低，读列 → `uint16_t key_val[6]`，XOR 检测 key_down/key_up，暂存事件
3. `keyboard_get_events()` — 返回本轮扫描检测到的 keyboard_event_t 列表

### config.h 改动

* `ROW_NUM` → 6, `COL_NUM` → 16
* 行/列 GPIO 引脚数组重写

## This Task Scope

**只写 device 层**（`keyboard_device.c` + `keyboard_device.h` + `config.h` 矩阵部分）。
app 层（`keyboard_app.c`）由用户后续自己处理逻辑应用。

## Acceptance Criteria

* [ ] `idf.py build` 零错误零警告
* [ ] `keyboard_init()` 正确配置 6 输出 + 16 输入 GPIO
* [ ] `keyboard_scan()` 逐行扫描，XOR 检测 key_down/key_up
* [ ] `keyboard_get_events()` 返回检测到的按键事件

## Out of Scope

* app 层 `task_keyboard()` 改写
* 省电模式 / 组合键 / 长按检测
* malloc / calloc
* GPTimer / ISR

## Technical Notes

* 用户 STM32 参考：`D:\keil5project\STM32_Test\16zhenti\APP\key_app.c` — `key_proc()` 的 XOR 三连
* 参考工程：`D:\a_colleage\esp-iot-solution-reference\components\keyboard_button\` — 矩阵扫描算法
