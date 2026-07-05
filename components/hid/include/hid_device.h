#ifndef SMARTKB_HID_DEVICE_H
#define SMARTKB_HID_DEVICE_H

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*--------------------------------------------------------------------+
 * HID 键盘 device 层 —— 公开 API
 *
 * device 层只做纯硬件/USB 操作，不调 FreeRTOS API。
 * app 层（main/app/hid_app.c）负责在 FreeRTOS task 里调用这些函数，
 * 把键盘扫描事件 → 键码转换 → USB 报告串起来。
 *
 * 头文件声明阶段（对应学习进度 ⑤）：
 *   两个 API：hid_init() 初始化，hid_keyboard_report() 发报告。
 *--------------------------------------------------------------------*/

/**
 * @brief 初始化 USB HID 键盘设备
 *
 * 调用 tusb_init() 启动 TinyUSB 栈——配置 USB PHY、初始化 TinyUSB 核心、
 * 创建内部 device task。调用一次即可，之后 TinyUSB 自己跑，咱不需要
 * 额外创建 FreeRTOS 任务或周期性调用 tud_task()。
 *
 * 前置条件：sdkconfig 里开启 CONFIG_TINYUSB_ENABLED=y
 *          （Component config → USB-OTG → TinyUSB Stack）
 */
void hid_init(void);

/**
 * @brief Process pending TinyUSB device events.
 *
 * TinyUSB does not create the FreeRTOS USB device task for this project. The
 * app layer must call this periodically from a task so control transfers,
 * enumeration, HID reports, and CDC traffic are serviced.
 */
void hid_usb_task(void);

/**
 * @brief 发送标准引导键盘报告（8 字节，6KRO）
 *
 * 8 字节报告在函数内部拼装，通过 tud_hid_report() 发送。
 * 如果上一个报告还没被主机取走（tud_hid_ready() == false），
 * 本次调用静默丢弃——调用方（app 层键盘 task）的下一次扫描自然会重试。
 *
 * 报告格式（Boot Protocol Keyboard）：
 *   字节 0: 修饰键位图（8 bit 各控制一个修饰键）
 *   字节 1: 保留（永远 0x00）
 *   字节 2~7: 6 个键码槽（每个 1 字节，0~255 的 HID Usage ID）
 *
 * @param modifier  修饰键位图，bit0~7 依次对应：
 *                  bit0 = 左 Ctrl    bit4 = 右 Ctrl
 *                  bit1 = 左 Shift   bit5 = 右 Shift
 *                  bit2 = 左 Alt     bit6 = 右 Alt
 *                  bit3 = 左 GUI     bit7 = 右 GUI
 * @param keycode   6 个键码的数组（USB HID Usage ID，如 0x04='A'）。
 *                  未使用的槽位必须填 0x00。
 *                  想"松开所有键"：modifier=0, keycode 全填 0x00。
 */
void hid_keyboard_report(uint8_t modifier, const uint8_t keycode[6]);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_HID_DEVICE_H */
