#ifndef SMARTKB_WIFI_DEVICE_H
#define SMARTKB_WIFI_DEVICE_H

#include "config.h"
#include <stdbool.h>
#include "esp_wifi.h"
#include "esp_netif.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化 WiFi STA（Station 模式）
 *
 * 启动时由 scheduler 自动调用一次。内部完成：
 * - TCP/IP 协议栈初始化
 * - WiFi 事件回调注册
 * - 自动连接 config.h 中配置的 WIFI_SSID / WIFI_PASSWORD
 *
 * 初始化后 WiFi 自动运行：连上 → 保持，断线 → 自动重试（最多 10 次）。
 * 其他 task 无需手动操作 WiFi，只需通过 wifi_get_state() 查询当前状态。
 */
void wifi_init(void);

/**
 * @brief WiFi 连接状态枚举
 *
 * 状态流转：
 *   IDLE → CONNECTING → ONLINE  (连上了)
 *                    → RETRYING → ONLINE 或 FAILED (重试 10 次放弃)
 */
typedef enum {
    WIFI_DEVICE_IDLE = 0,       /**< 初始态，wifi_init() 尚未被调用 */
    WIFI_DEVICE_CONNECTING,     /**< 正在连接 AP */
    WIFI_DEVICE_RETRYING,       /**< 断线，正在重试 */
    WIFI_DEVICE_ONLINE,         /**< 已连接，已获取 IP */
    WIFI_DEVICE_FAILED,         /**< 连接失败（重试 10 次后放弃） */
} wifi_device_status_t;

/**
 * @brief WiFi 完整状态快照
 *
 * 通过 wifi_get_state() 获取，包含连接状态、IP 等全部信息。
 */
typedef struct {
    wifi_device_status_t status;   /**< 当前连接状态 */
    bool got_ip;                   /**< 是否已获取到 IP 地址 */
    uint8_t retry_count;           /**< 当前重试次数 */
    esp_ip4_addr_t ip;             /**< IPv4 地址（仅在 ONLINE 时有效） */
} wifi_device_state_t;

/**
 * @brief 获取当前 WiFi 状态
 *
 * @return 当前状态快照（值拷贝，可安全读取）
 *
 * 用法：
 * @code
 *   wifi_device_state_t state = wifi_get_state();
 *   if (state.status == WIFI_DEVICE_ONLINE) {
 *       // 已联网，可以做 HTTP/MQTT 请求
 *   }
 * @endcode
 */
wifi_device_state_t wifi_get_state(void);

/**
 * @brief 将状态枚举转为可显示的 8 字符状态文本
 *
 * 专为 OLED 竖屏设计（每行最多 4 个中文字符 = 8 个 ASCII 字符）。
 *
 * @param status 状态枚举值
 * @return 状态文本字符串：
 *         IDLE→"WiFi:--"  CONNECTING→"WiFi:.."  RETRYING→"WiFi:Re"
 *         ONLINE→"WiFi:OK"  FAILED→"WiFi:FL"
 */
const char *wifi_get_status_text(wifi_device_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_WIFI_DEVICE_H */
