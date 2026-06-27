#ifndef SMARTKB_TUSB_CONFIG_H
#define SMARTKB_TUSB_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/*--------------------------------------------------------------------+
 * TinyUSB 设备配置
 *
 * TinyUSB 是 ESP-IDF 的托管组件，通过 main/idf_component.yml 声明依赖：
 *   espressif/tinyusb (>=0.17.0)
 *
 * 这个头文件必须放在全局 include 路径下——TinyUSB 内部用
 * #include "tusb_config.h" 来找它。咱在根 CMakeLists.txt 里加了
 * include_directories(components/hid) 就是为这个。
 *--------------------------------------------------------------------*/

/* 开启 HID + CDC 复合设备——键盘 + 串口一根 USB 线两用 */
#define CFG_TUD_ENABLED           1
#define CFG_TUSB_OS               OPT_OS_FREERTOS
#define CFG_TUD_MAX_SPEED         OPT_MODE_DEFAULT_SPEED
#define CFG_TUSB_RHPORT0_MODE     (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_ENDPOINT0_SIZE    64
#define CFG_TUD_HID               1
#define CFG_TUD_CDC               1

/* HID 端点缓冲区大小。USB Full Speed 每包最多 64 字节，
 * 咱的键盘报告才 8 字节，64 完全够用 */
#define CFG_TUD_HID_EP_BUFSIZE    64

/* CDC 端点缓冲区大小。PRD 定义单行命令最大 512 字节，
 * 但 Bulk 传输底层每包最多 64 字节，64 字节 FIFO 够用 */
#define CFG_TUD_CDC_RX_BUFSIZE    64
#define CFG_TUD_CDC_TX_BUFSIZE    64

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_TUSB_CONFIG_H */
