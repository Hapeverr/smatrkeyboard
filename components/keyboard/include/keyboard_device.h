/**
 * @file    keyboard_device.h
 * @brief   SmartKB 键盘矩阵扫描驱动 — device 层 API
 *
 * 6×17 矩阵，逐行拉低扫描。消抖由调用方的扫描间隔（5ms）保证。
 * app 层调用方只需：
 *   keyboard_scan();
 *   keyboard_event_t evts[8];
 *   uint8_t n = keyboard_get_events(evts, 8);
 */

#ifndef SMARTKB_KEYBOARD_DEVICE_H
#define SMARTKB_KEYBOARD_DEVICE_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief 按键事件结构体
 */
typedef struct {
    uint8_t row;                /**< row + col = 哪个键被按了（比如 row=2, col=5 就是第 2 行第 5 列交叉点的键）                      */
    uint8_t col;                
    bool    pressed;            /**< pressed = true 是按下，false 是松开   */ 
} keyboard_event_t;

/**
 * @brief 初始化键盘矩阵 GPIO（行输出 + 列输入上拉）。
 *
 * 调用时机：app_main 中框架初始化之后，scheduler 自动调用。
 */
void keyboard_init(void);

/**
 * @brief 执行一次全矩阵扫描 + 按键变化检测。
 *
 * 逐行拉低，读 COL_NUM 列状态 → 与上次快照对比，
 * 用 XOR 位运算检出 key_down / key_up，暂存到内部缓冲。
 * app 层 task 应每 5ms 调用一次。
 */
void keyboard_scan(void);

/**
 * @brief 取出本轮扫描检测到的按键事件。
 *
 * @param[out] events     输出缓冲区，由调用方提供
 * @param[in]  max_events 缓冲区容量（建议 ≥ 8）
 * @return 实际写入 events[] 的事件数（0 表示无新事件）
 */
uint8_t keyboard_get_events(keyboard_event_t *events, uint8_t max_events);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_KEYBOARD_DEVICE_H */
