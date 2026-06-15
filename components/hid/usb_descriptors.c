/*--------------------------------------------------------------------+
 * USB 描述符 — SmartKB HID 键盘的"自我介绍"
 *
 * 每个 USB 设备都必须提供描述符，告诉主机"我是什么、怎么跟我通信"。
 * 主机在枚举阶段按 4 步询问，咱一一应答：
 *
 *   1. 设备描述符      — "我是 SmartKB，VID 0x303A，USB 2.0"（18 字节）
 *   2. 配置描述符块    — "一个 HID 键盘接口，总线供电，100mA"（34 字节）
 *      ├ 配置描述符    — 供电方式 + 接口数量
 *      ├ 接口描述符    — HID Boot Keyboard（核心识别码 0x03/0x01/0x01）
 *      ├ HID 类描述符  — "报告描述符在那边，长度是 sizeof(desc_hid_report)"
 *      └ 端点描述符    — "IN、中断传输、每 10ms 轮询"
 *   3. HID 报告描述符  — "8 字节：修饰键 + 保留 + 6 键码"（TUD_HID_REPORT_DESC_KEYBOARD 宏）
 *   4. 字符串描述符    — "制造商: SmartKB, 产品: SmartKB Keyboard"（UTF-16LE）
 *
 * 规范参考：
 *   USB 2.0 spec §9.6       — 标准描述符
 *   HID 1.11 spec §6.2      — HID 类描述符
 *   USB HID Usage Tables §4 — 键盘用法
 *--------------------------------------------------------------------*/

#include "usb_descriptors.h"
#include "tusb.h"
#include "class/hid/hid_device.h"   /* TUD_HID_REPORT_DESC_KEYBOARD 宏 */

/* ========================================================================
 * ① 设备描述符（Device Descriptor）— 18 字节
 *
 * USB 2.0 spec §9.6.1, Table 9-8。
 * 每个 USB 设备有且仅有一个设备描述符。
 *
 * 关键字段：
 *   bDeviceClass = 0 → 表示"类别信息在接口描述符里说"
 *     这是 HID 设备的标准做法——HID 是接口级别的概念。
 *   bMaxPacketSize0 = 64 → EP0（控制端点）每包最大 64 字节
 *   VID:PID = 0x303A:0x4002 → Espressif 测试 VID + 自定义 PID
 *   bNumConfigurations = 1 → 只有一个配置（单功能键盘）
 * ======================================================================== */

static const uint8_t desc_device[] = {
    18,                         /* bLength            — 永远是 18              */
    TUSB_DESC_DEVICE,           /* bDescriptorType    — 1 = DEVICE             */
    0x00, 0x02,                 /* bcdUSB             — USB 2.0（小端序）       */
    0x00,                       /* bDeviceClass       — 0（类别看接口描述符）   */
    0x00,                       /* bDeviceSubClass    — 0                       */
    0x00,                       /* bDeviceProtocol    — 0                       */
    64,                         /* bMaxPacketSize0    — EP0 最大包大小          */
    0x3A, 0x30,                 /* idVendor           — 0x303A（Espressif 测试）*/
    0x02, 0x40,                 /* idProduct          — 0x4002（自定义）         */
    0x00, 0x01,                 /* bcdDevice          — 1.0（小端序）           */
    1,                          /* iManufacturer      — 字符串索引 1            */
    2,                          /* iProduct           — 字符串索引 2            */
    3,                          /* iSerialNumber      — 字符串索引 3            */
    1,                          /* bNumConfigurations — 就一个配置              */
};

/* ========================================================================
 * ② HID 报告描述符（HID Report Descriptor）
 *
 * 由 TUD_HID_REPORT_DESC_KEYBOARD() 宏生成。
 *
 * 作用：告诉主机"我发给你的 8 个字节分别是什么意思"——
 * 它不是按键数据本身，而是数据格式的说明书。主机枚举时读到它，
 * 在 HID 驱动里建一个解析器，之后每次收到 8 字节报告就按这个来解读。
 *
 * 宏展开后定义了三段信息：
 *   a) 修饰键位图：1 字节 × 8 bit，每个 bit 控制一个修饰键（Ctrl/Shift/Alt/GUI）
 *   b) 保留字节：   1 字节 × 8 bit，恒为 0（历史兼容填充）
 *   c) 键码数组：  6 字节 × 8 bit，每字节是一个 0~255 的 HID Usage ID（6KRO）
 *   附带 LED 输出通道（主机→键盘，控制 CapsLock 等，咱暂不处理）
 *
 * 宏括号 () 里没参数 = 不附加 Report ID（单键盘，非复合设备）。
 * 如果是键盘+鼠标复合设备，才写 TUD_HID_REPORT_DESC_KEYBOARD( HID_REPORT_ID(1) )。
 *
 * 注意：desc_hid_report 必须定义在 desc_configuration 之前，
 * 因为 HID 类描述符里用了 sizeof(desc_hid_report)。C 语言声明顺序规则：
 * 引用一个数组的 sizeof 之前，数组声明必须已可见。
 * ======================================================================== */

static const uint8_t desc_hid_report[] = {
    TUD_HID_REPORT_DESC_KEYBOARD()
};

/* ========================================================================
 * ③ 配置描述符块（Configuration Block）— 34 字节
 *
 * 这是一个连续字节数组，TinyUSB 一次返回给主机。
 * 主机从左到右解析，看到 bLength + bDescriptorType 就知道
 * "哦，接下来 9 字节是配置描述符" → 解析完继续往后 → "哦，接下来
 * 9 字节是接口描述符"……直到 34 字节全部解析完毕。
 *
 * 布局： [配置 9B] + [接口 9B] + [HID类 9B] + [端点 7B] = 34 字节
 * ======================================================================== */

static const uint8_t desc_configuration[] = {
    /* --- 配置描述符（9 字节）--- */
    9,                          /* bLength                                */
    TUSB_DESC_CONFIGURATION,    /* bDescriptorType — 2 = CONFIGURATION    */
    34, 0x00,                   /* wTotalLength    — 34 字节总长（小端序） */
    1,                          /* bNumInterfaces  — 1（只有键盘）        */
    1,                          /* bConfigValue    — 配置编号 #1          */
    0,                          /* iConfiguration  — 没有字符串描述       */
    0xA0,                       /* bmAttributes    — 总线供电 + 远程唤醒   */
    50,                         /* bMaxPower       — 100 mA（×2 mA 单位） */

    /* --- 接口描述符（9 字节）--- *
     *                                                                    *
     * 核心识别码 bInterfaceClass : bInterfaceSubClass : bInterfaceProtocol
     *           = 0x03          : 0x01              : 0x01
     *           = HID           : Boot Interface    : Keyboard
     *
     * 这三个字节连起来读：我是一个 HID 设备，支持引导协议，我是键盘。
     * Windows 设备管理器里"键盘"分类就靠这个三元组。
     *
     * bInterfaceSubClass=1 (Boot Interface) 意味着 BIOS/UEFI 阶段
     * 就能用——开机按 Del 进设置不需要操作系统加载驱动。         */
    9,                          /* bLength                                */
    TUSB_DESC_INTERFACE,        /* bDescriptorType    — 4 = INTERFACE      */
    0,                          /* bInterfaceNumber   — 接口 #0           */
    0,                          /* bAlternateSetting  — 0（无备用设置）    */
    1,                          /* bNumEndpoints      — 1 个端点（IN）     */
    0x03,                       /* bInterfaceClass    — 3 = HID           */
    0x01,                       /* bInterfaceSubClass — 1 = Boot Interface*/
    0x01,                       /* bInterfaceProtocol — 1 = Keyboard      */
    0,                          /* iInterface         — 没有字符串描述     */

    /* --- HID 类描述符（9 字节）--- *
     *                                                                    *
     * 这个描述符不在 USB 2.0 规范里，而是 HID 1.11 规范 §6.2 定义的。
     * 作用就像图书馆的目录卡片——告诉主机"报告描述符在哪儿、有多长"。
     *
     * bDescriptorType=0x21(33) 是 HID 类专属类型码，不在标准
     * 1~5 的范围内。主机看到 0x21 就知道要按 HID 协议来解析。
     *
     * wDescriptorLength 用 sizeof(desc_hid_report) 自动算，
     * 不用写死一个数——将来换宏也不用改。拆成两个 uint8_t
     * 是为了避免 uint16_t 在 uint8_t 数组中的对齐和字节序问题。   */
    9,                          /* bLength                                */
    0x21,                       /* bDescriptorType    — 33 = HID          */
    0x11, 0x01,                 /* bcdHID             — HID 1.11（小端序） */
    0,                          /* bCountryCode       — 不指定布局（OS管） */
    1,                          /* bNumDescriptors    — 1 个下级描述符     */
    0x22,                       /* bDescriptorType2   — 34 = Report       */
    (uint8_t)(sizeof(desc_hid_report)),       /* wDescriptorLength — 低字节 */
    (uint8_t)(sizeof(desc_hid_report) >> 8),   /* wDescriptorLength — 高字节 */

    /* --- 端点描述符（7 字节）--- *
     *                                                                    *
     * 真正干活的数据通道——按键报告就是通过这个端点发给电脑的。
     *
     * bEndpointAddress=0x81：bit7=1 是 IN（设备→主机），编号 #1
     * bmAttributes=0x03：中断传输（Interrupt）——键盘用这个保证定时上报
     * wMaxPacketSize=64：每包最多 64 字节（8 字节报告绰绰有余）
     * bInterval=10：每 10ms 主机轮询一次 = 每秒 100 次按键检测         */
    7,                          /* bLength                                */
    TUSB_DESC_ENDPOINT,         /* bDescriptorType  — 5 = ENDPOINT         */
    0x81,                       /* bEndpointAddress — IN，端点 #1          */
    0x03,                       /* bmAttributes     — 中断传输（Interrupt） */
    64, 0x00,                   /* wMaxPacketSize   — 64 字节（小端序）    */
    10,                         /* bInterval        — 10ms 轮询间隔        */
};

/* ========================================================================
 * ④ 字符串描述符（String Descriptors）— UTF-16LE 编码
 *
 * 三组字符串给设备人类可读的名字：
 *   索引 0: 语言 ID 列表（必须存在，只支持英语 US）
 *   索引 1: 制造商 → "SmartKB"
 *   索引 2: 产品名 → "SmartKB Keyboard"
 *   索引 3: 序列号 → "000001"
 *
 * 格式：uint16_t 数组。第一个 uint16_t 是描述符头
 * [bDescriptorType<<8 | bLength]，后面每 uint16_t 一个 UTF-16LE 码点。
 * ASCII 字符零扩展到 16 位就是合法的 UTF-16LE。
 * ======================================================================== */

/*
 * 拼装 USB 字符串描述符头两个字节。
 * 输入字符数，输出一个 uint16_t：高字节 = bDescriptorType(3)，低字节 = bLength。
 *
 * 以 "SmartKB"（7 字符）为例：
 *   bLength = 2（头） + 7×2（字符） = 16 = 0x10
 *   bDescriptorType = 3 = 0x03 → 3 << 8 = 0x0300
 *   | 拼起来 = 0x0310，小端存入内存变成 [0x10, 0x03]
 *   主机读到 bLength=16, bDescriptorType=3(STRING) ✓
 */
#define USB_STR_HEADER(char_count)  ((uint16_t)((3U << 8) | (2U + (char_count) * 2U)))

/* 索引 0: 语言 ID 列表 — 英语 (US) = 0x0409 */
static const uint16_t desc_str_langid[] = {
    USB_STR_HEADER(1),
    0x0409,                     /* English (United States) */
};

/* 索引 1: 制造商 — "SmartKB"（7 字符） */
static const uint16_t desc_str_manufacturer[] = {
    USB_STR_HEADER(7),
    'S', 'm', 'a', 'r', 't', 'K', 'B',
};

/* 索引 2: 产品名 — "SmartKB Keyboard"（15 字符） */
static const uint16_t desc_str_product[] = {
    USB_STR_HEADER(15),
    'S', 'm', 'a', 'r', 't', 'K', 'B', ' ',
    'K', 'e', 'y', 'b', 'o', 'a', 'r', 'd',
};

/* 索引 3: 序列号 — "000001"（6 字符） */
static const uint16_t desc_str_serial[] = {
    USB_STR_HEADER(6),
    '0', '0', '0', '0', '0', '1',
};

/* ========================================================================
 * ⑤ 描述符回调 — 枚举时被 TinyUSB 调用
 *
 * 这四个函数咱只写不调——TinyUSB 在枚举过程中按函数名找到并调用它们。
 * 函数名必须跟 TinyUSB 约定一模一样，差一个字母链接阶段就报错。
 * TinyUSB 内部自带 weak（弱符号）空版本，咱的同名强符号覆盖它。
 *
 * 枚举全流程：
 *   主机问"你是谁？"         → tud_descriptor_device_cb()        → desc_device
 *   主机问"你怎么工作？"      → tud_descriptor_configuration_cb() → desc_configuration
 *   主机问"按键数据格式？"     → tud_hid_descriptor_report_cb()   → desc_hid_report
 *   主机问"你叫什么？(idx=1)" → tud_descriptor_string_cb(1, ...)  → desc_str_manufacturer
 *   主机问"你叫什么？(idx=2)" → tud_descriptor_string_cb(2, ...)  → desc_str_product
 *   主机问"你叫什么？(idx=3)" → tud_descriptor_string_cb(3, ...)  → desc_str_serial
 * ======================================================================== */

uint8_t const *tud_descriptor_device_cb(void)
{
    return desc_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;                /* 咱只有一个配置，不管 index */
    return desc_configuration;
}

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    (void)instance;             /* 咱只有一个 HID 接口 */
    return desc_hid_report;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;

    /* index 0 = 语言列表, 1 = 制造商, 2 = 产品, 3 = 序列号 */
    switch (index) {
    case 0:  return desc_str_langid;
    case 1:  return desc_str_manufacturer;
    case 2:  return desc_str_product;
    case 3:  return desc_str_serial;
    default: return NULL;       /* 无效索引 → 主机收到 STALL */
    }
}
