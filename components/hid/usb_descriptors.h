#ifndef SMARTKB_USB_DESCRIPTORS_H
#define SMARTKB_USB_DESCRIPTORS_H

#include "tusb.h"

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------+
 * USB 描述符回调声明
 *
 * 这 4 个回调是咱跟 TinyUSB 的约定接口——枚举时 TinyUSB 按函数名
 * 找到它们并调用，咱只需要返回对应描述符数组的指针就行。
 * 函数名必须跟 TinyUSB 规定的一模一样，差一个字母链接阶段就报错。
 *
 * USB 设备的"自我介绍"分 5 层（枚举时主机按顺序询问）：
 *   1. 设备描述符      — 我是谁（VID/PID、USB 版本）
 *   2. 配置描述符块    — 我怎么工作（供电方式、包含几个接口、端点）
 *      ├ 接口描述符    — 我是 HID Boot Keyboard（核心识别码 0x03/0x01/0x01）
 *      ├ HID 类描述符  — 报告描述符在哪儿、有多长
 *      └ 端点描述符    — 数据走 IN 端点、中断传输、每 10ms 轮询一次
 *   3. HID 报告描述符  — 按键数据的格式："8 字节 = 修饰键 + 保留 + 6 键码"
 *   4. 字符串描述符    — 人类可读名（制造商/产品名/序列号，UTF-16LE 编码）
 *
 * 枚举过程：
 *   主机问"你是谁？"         → tud_descriptor_device_cb()
 *   主机问"你怎么工作？"      → tud_descriptor_configuration_cb()
 *   主机问"按键数据怎么解析？" → tud_hid_descriptor_report_cb()
 *   主机问"你叫什么？"        → tud_descriptor_string_cb()
 *--------------------------------------------------------------------*/

/** 设备描述符 — 18 字节。VID=0x303A(Espressif 测试用), PID=0x4002, USB 2.0。
 *  枚举第一阶段被调用。 */
uint8_t const *tud_descriptor_device_cb(void);

/** 配置描述符块 — 34 字节，内含 4 个连续描述符：
 *     [配置 9B] + [接口 9B] + [HID类 9B] + [端点 7B]
 *  @param index  配置编号，咱只有一个配置所以忽略 */
uint8_t const *tud_descriptor_configuration_cb(uint8_t index);

/** HID 报告描述符 — TUD_HID_REPORT_DESC_KEYBOARD() 宏展开的一串字节。
 *  告诉主机 8 字节键盘报告的格式：字节 0=修饰键位图、字节 1=保留、
 *  字节 2~7=6 个键码槽（6KRO）。 */
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance);

/** 字符串描述符 — UTF-16LE 编码的人类可读名称（uint16_t 数组）。
 *  index 0 = 语言列表（英语 US）
 *  index 1 = 制造商 "SmartKB"
 *  index 2 = 产品名 "SmartKB Keyboard"
 *  index 3 = 序列号 "000001"
 *  无效 index 返回 NULL，主机收到 STALL。 */
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_USB_DESCRIPTORS_H */
