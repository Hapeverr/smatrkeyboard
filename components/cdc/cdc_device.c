/**
 * @file    cdc_device.c
 * @brief   SmartKB CDC 串口 device 层实现
 * @author  hapever
 * @date    2026-06-25
 *
 * 纯硬件/USB 操作层——不调 FreeRTOS API。
 * 封装 TinyUSB CDC 读写，提供字节流接口给 app 层。
 */

#include "cdc_device.h"
#include "esp_log.h"
#include "tusb.h"
#include "esp_timer.h"
#include <string.h>

static const char *TAG = "cdc";

/* CLIP 时间戳 — 由 cdc_notify_clip_sent() 写入，cdc_clip_elapsed_ms() 读取 */
static int64_t s_clip_sent_us = 0;

void cdc_init(void)
{
    s_clip_sent_us = 0;
    ESP_LOGI(TAG, "CDC device layer ready (TinyUSB composite: HID+CDC)");
}

int cdc_read_bytes(uint8_t *buf, int max_len)
{
    if (buf == NULL || max_len <= 0) {
        return 0;
    }

    if (!tud_cdc_connected()) {
        return 0;
    }

    uint32_t avail = tud_cdc_available();
    if (avail == 0) {
        return 0;
    }

    int to_read = (int)(avail > (uint32_t)max_len ? (uint32_t)max_len : avail);
    return (int)tud_cdc_read(buf, (uint32_t)to_read);
}

void cdc_write_string(const char *str)
{
    if (str == NULL || str[0] == '\0') {
        return;
    }

    if (!tud_cdc_connected()) {
        return;
    }

    size_t len = strlen(str);
    uint32_t written = tud_cdc_write(str, len);
    (void)tud_cdc_write_flush();

    if (written < len) {
        ESP_LOGW(TAG, "CDC write truncated: %" PRIu32 "/%zu", written, len);
    }
}

bool cdc_is_connected(void)
{
    return tud_cdc_connected();
}

void cdc_notify_clip_sent(void)
{
    s_clip_sent_us = esp_timer_get_time();
}

uint32_t cdc_clip_elapsed_ms(void)
{
    if (s_clip_sent_us == 0) {
        return UINT32_MAX;
    }
    int64_t now_us = esp_timer_get_time();
    int64_t elapsed_us = now_us - s_clip_sent_us;
    if (elapsed_us < 0) {
        return 0;
    }
    return (uint32_t)(elapsed_us / 1000);
}
