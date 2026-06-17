#ifndef SMARTKB_RGB_DEVICE_H
#define SMARTKB_RGB_DEVICE_H

#include "config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief RGB 颜色值（0~255）
 *
 * 用 rgb_make_color(r, g, b) 或 rgb_color_from_hsv(h, s, v) 来构造。
 */
typedef struct {
    uint8_t red;     /**< 红色分量 0~255 */
    uint8_t green;   /**< 绿色分量 0~255 */
    uint8_t blue;    /**< 蓝色分量 0~255 */
} rgb_color_t;

/**
 * @brief RGB 灯光效果枚举
 */
typedef enum {
    RGB_EFFECT_OFF = 0,   /**< 关灯 */
    RGB_EFFECT_SOLID,     /**< 常亮 — 一种颜色一直亮 */
    RGB_EFFECT_BLINK,     /**< 闪烁 — 一亮一灭循环 */
    RGB_EFFECT_BREATH,    /**< 呼吸 — 渐明渐暗循环 */
} rgb_effect_t;

/**
 * @brief RGB 灯光命令 — 描述"怎么亮"
 *
 * 填好这个结构体，通过 rgb_send_command() 丢进队列，
 * task_rgb 收到后会按参数执行效果。
 *
 * duration_ms = 0 表示永远不自动停止（常亮/无限呼吸）。
 */
typedef struct {
    rgb_effect_t effect;       /**< 灯光效果：SOLID/BLINK/BREATH/OFF */
    rgb_color_t color;         /**< 目标颜色 */
    uint8_t brightness;        /**< 亮度 0~255，0=最暗，255=最亮 */
    uint32_t period_ms;        /**< 闪烁/呼吸的周期（毫秒），仅 BLINK/BREATH 有效 */
    uint32_t duration_ms;      /**< 效果总时长（毫秒），0=无限持续 */
} rgb_command_t;

/**
 * @brief 初始化 WS2812B RGB LED
 *
 * 启动时由 scheduler 自动调用一次，通过 RMT 硬件协议驱动 IO47 上的灯珠。
 * 初始化后 LED 默认熄灭，需通过命令队列发送命令才会亮。
 */
void rgb_init(void);

/**
 * @brief 设置全局亮度
 *
 * @param brightness 0~255，后续所有 rgb_set_color/rgb_set_rgb/rgb_set_hsv
 *                   都会受此亮度缩放
 * @return ESP_OK
 *
 * @note 这是"软亮度"：存在 RAM 变量中，改变后影响后续显示但不会立即刷新硬件。
 */
esp_err_t rgb_set_brightness(uint8_t brightness);

/**
 * @brief 获取当前全局亮度
 *
 * @return 亮度值 0~255
 */
uint8_t rgb_get_brightness(void);

/**
 * @brief 设置灯珠颜色（直接给 rgb_color_t）
 *
 * @param color 目标颜色
 * @return ESP_OK 成功，ESP_ERR_INVALID_STATE 灯珠未初始化
 *
 * @note 一般不要直接调这个函数，应通过 rgb_command_t 命令队列让 task_rgb 执行。
 */
esp_err_t rgb_set_color(rgb_color_t color);

/**
 * @brief 设置灯珠颜色（快捷版 — 直接给 RGB 三值）
 *
 * @param red   红色 0~255
 * @param green 绿色 0~255
 * @param blue  蓝色 0~255
 * @return ESP_OK 成功
 *
 * 等价于 rgb_set_color(rgb_make_color(red, green, blue))
 */
esp_err_t rgb_set_rgb(uint8_t red, uint8_t green, uint8_t blue);

/**
 * @brief 设置灯珠颜色（HSV 色相版）
 *
 * @param hue        色相 0~359（度），如 0=红 120=绿 240=蓝
 * @param saturation 饱和度 0~255，0=纯白，255=纯色
 * @param value      明度 0~255
 * @return ESP_OK 成功
 *
 * 内部将 HSV 转为 RGB 后调 rgb_set_color()。
 * 适合做彩虹渐变等以色相为主导的效果。
 */
esp_err_t rgb_set_hsv(uint16_t hue, uint8_t saturation, uint8_t value);

/**
 * @brief 关闭 LED（熄灭）
 *
 * @return ESP_OK 成功，ESP_ERR_INVALID_STATE 灯珠未初始化
 */
esp_err_t rgb_off(void);

/* ──────── 快捷工厂函数：构造颜色/命令，不操作硬件 ──────── */

/** @brief 构造颜色值 */
rgb_color_t rgb_make_color(uint8_t red, uint8_t green, uint8_t blue);

/** @brief HSV → RGB 颜色转换（纯计算，不操作硬件） */
rgb_color_t rgb_color_from_hsv(uint16_t hue, uint8_t saturation, uint8_t value);

/** @brief 构造"关灯"命令 */
rgb_command_t rgb_make_off(void);

/** @brief 构造"常亮"命令（颜色 + 亮度） */
rgb_command_t rgb_make_solid(rgb_color_t color, uint8_t brightness);

/** @brief 构造"闪烁"命令（颜色 + 亮度 + 周期 + 时长） */
rgb_command_t rgb_make_blink(rgb_color_t color, uint8_t brightness,
                             uint32_t period_ms, uint32_t duration_ms);

/** @brief 构造"呼吸"命令（颜色 + 亮度 + 周期 + 时长） */
rgb_command_t rgb_make_breath(rgb_color_t color, uint8_t brightness,
                              uint32_t period_ms, uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_RGB_DEVICE_H */
