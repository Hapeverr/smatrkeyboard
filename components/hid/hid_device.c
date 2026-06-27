/*--------------------------------------------------------------------+
 * HID Device 层 — TinyUSB 键盘驱动实现
 *
 * 这文件干三件事：
 *   1. hid_init()             — 启动 TinyUSB 栈
 *   2. hid_keyboard_report()  — 拼 8 字节报告发给主机
 *   3. 三个 TinyUSB 回调      — 报告完成/GET_REPORT/SET_REPORT
 *
 * device 层的约定：只做纯硬件/USB 操作，不调 FreeRTOS API
 * （不调 xTaskCreate / vTaskDelay / xQueueSend）。
 *
 * app 层（main/app/hid_app.c）后续会从 FreeRTOS task 里调用这些 API，
 * 串起 键盘扫描事件 → 键码查表 → USB 报告上报 全链路。
 *
 * 学习进度 ⑥ — 初始化 + 报告发送 + 回调机制：
 *   - hid_init()      → tusb_init()，一行调用搞定 USB PHY + 核心 + 内部任务
 *   - hid_keyboard_report() → 拼 8 字节数组，tud_hid_report() 发送
 *   - 三个回调         → TinyUSB 在特定时机按函数名调用咱的回调
 *
 * 回调机制类比：就像 STM32 的 USART 中断服务函数（ISR），
 * 函数名必须跟 TinyUSB 约定的名字一模一样。覆盖 TinyUSB 内部自带的
 * weak（弱符号）空函数，实现"同名函数 = 回调入口"的效果。
 *--------------------------------------------------------------------*/

#include "hid_device.h"
#include "esp_log.h"
#include "esp_private/usb_phy.h"
#include "tusb.h"
#include "class/hid/hid_device.h"   /* tud_hid_ready, tud_hid_report, 回调声明 */
#include <assert.h>

static const char *TAG = "hid";
static usb_phy_handle_t s_usb_phy;

static bool hid_usb_phy_init(void)
{
    if (s_usb_phy != NULL) {
        return true;
    }

    usb_phy_config_t phy_config = {
        .controller = USB_PHY_CTRL_OTG,
        .target = USB_PHY_TARGET_INT,
        .otg_mode = USB_OTG_MODE_DEVICE,
        .otg_speed = USB_PHY_SPEED_UNDEFINED,
    };

    esp_err_t err = usb_new_phy(&phy_config, &s_usb_phy);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "usb_new_phy() failed: %s", esp_err_to_name(err));
        return false;
    }

    return true;
}

/* ========================================================================
 * hid_init — 启动 TinyUSB 栈
 *
 * 调用一次即可。tusb_init() 内部做了三件事：
 *   ① 配置 ESP32-S3 的 USB PHY（物理层）
 *   ② 初始化 TinyUSB 核心数据结构
 *   ③ 创建 TinyUSB 内部 device task（咱不需要手动调 tud_task()）
 *
 * 调用之后设备随时可以枚举——一旦主机发来 bus reset，
 * usb_descriptors.c 里的 4 个回调就开始应答。
 *
 * Menuconfig 前置条件（告知用户，不自动改 sdkconfig）：
 *   CONFIG_TINYUSB_ENABLED=y
 *   Component config → USB-OTG → TinyUSB Stack → Enable TinyUSB
 * ======================================================================== */

void hid_init(void)
{
    ESP_LOGI(TAG, "initializing USB HID keyboard device");

    if (!hid_usb_phy_init()) {
        return;
    }

    /*
     * tusb_init() 返回 false 通常意味着 TinyUSB 没在 menuconfig 里打开。
     * 告诉用户去开 CONFIG_TINYUSB_ENABLED。
     */
    if (!tusb_init())
    {
        ESP_LOGE(TAG, "tusb_init() failed — check CONFIG_TINYUSB_ENABLED");
        return;
    }

    ESP_LOGI(TAG, "initialized — waiting for USB host connection");
}

void hid_usb_task(void)
{
    if (!tusb_inited()) {
        return;
    }

    tud_task_ext(0, false);
}

/* ========================================================================
 * hid_keyboard_report — 发送 8 字节引导键盘报告
 *
 * 报告格式（Boot Protocol Keyboard, 6KRO）：
 *   字节 0: 修饰键位图（8 个 bit，各对应一个修饰键）
 *   字节 1: 保留（永远 0x00）
 *   字节 2~7: 6 个键码槽（每个 1 字节，填 USB HID Usage ID）
 *
 * 6KRO = 最多同时报 6 个普通键 + 8 个修饰键。
 * 松开所有键：modifier=0, keycode[0..5] 全填 0x00。
 *
 * 如果 tud_hid_ready() 返回 false（上一个报告还没被主机取走），
 * 本次调用静默丢弃——app 层键盘 task 每 ~5ms 扫描一次，自然会重试。
 * ======================================================================== */

void hid_keyboard_report(uint8_t modifier, const uint8_t keycode[6])
{
    assert(keycode != NULL);

    /* tud_hid_ready() = false → 上个报告还在发送中，丢弃本次 */
    if (!tud_hid_ready()) {
        return;
    }

    /* 拼装 8 字节引导键盘报告。
     * tud_hid_report(report_id, data, len) 发给主机。
     * report_id=0 对应 HID 报告描述符里没加 Report ID（只有一个 HID 接口）。 */
    uint8_t report[8] = {
        modifier,
        0x00,                       /* 保留 — 永远是 0 */
        keycode[0],
        keycode[1],
        keycode[2],
        keycode[3],
        keycode[4],
        keycode[5],
    };

    tud_hid_report(0, report, sizeof(report));
}

/* ========================================================================
 * TinyUSB HID 回调
 *
 * 这三个函数咱只写不调——TinyUSB 栈在对应事件发生时按函数名找到并调用。
 * TinyUSB 内部自带 weak（弱符号）空版本，咱的同名强符号函数覆盖它。
 *
 * 类比：就像 STM32 的 USART1_IRQHandler()，名字对上了就是中断服务函数。
 * 回调位置看 TinyUSB 源码 src/device/usbd.c:1144 附近。
 * ======================================================================== */

/*
 * 报告发送完成回调 — 主机已成功收走报告
 *
 * 目前是空函数，什么也不做。以后如果需要"等上一个报告发完再发下一个"，
 * 可以在这里设个标志位通知 app 层。
 */
void tud_hid_report_complete_cb(uint8_t itf, uint8_t const *report,
                                uint16_t len)
{
    (void)itf;
    (void)report;
    (void)len;
    /* 暂时空着。以后可以在这里通知 app 层：报告已发送，可以塞下一个了 */
}

/*
 * GET_REPORT 回调 — 主机主动请求键盘报告
 *
 * 引导键盘不需要实现这个——主机通过中断端点定时轮询获取按键数据，
 * 不走 GET_REPORT 控制传输。返回 0 让 USB 控制器回 STALL。
 */
uint16_t tud_hid_get_report_cb(uint8_t itf, uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen)
{
    (void)itf;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)reqlen;
    return 0;   /* 不实现 → 主机收到 STALL */
}

/*
 * SET_REPORT 回调 — 主机发数据给键盘
 *
 * 键盘 LED 状态（CapsLock / NumLock / ScrollLock）就是通过这个回调来的。
 * 报告描述符里声明了 LED OUTPUT 通道，所以主机会发 1 字节 LED 位图过来。
 *
 * LED 处理不在当前范围，数据静默忽略。以后如果要让 CapsLock 灯亮，
 * 就在这里解析 buffer[0] 的 bit 位，转发给显示/蜂鸣器任务。
 */
void tud_hid_set_report_cb(uint8_t itf, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize)
{
    (void)itf;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)bufsize;
    /* LED 状态暂不处理。以后解析 buffer 里的键盘 LED 位图：
     *   bit0 = NumLock, bit1 = CapsLock, bit2 = ScrollLock */
}
