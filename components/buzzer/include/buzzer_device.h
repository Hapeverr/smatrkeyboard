#ifndef SMARTKB_BUZZER_DEVICE_H
#define SMARTKB_BUZZER_DEVICE_H

#include "config.h"
#include "driver/ledc.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化蜂鸣器硬件（LEDC PWM）
 *
 * 启动时由 scheduler 自动调用一次，配置 GPIO10 为 LEDC 输出。
 * 初始化后蜂鸣器默认静音，需通过命令队列发送命令才会响。
 */
void buzzer_init(void);

/**
 * @brief 让蜂鸣器开始响
 *
 * @param freq_hz      频率（Hz），如 1000 = 标准"嘀"声
 * @param duty_percent 占空比 0~100，控制音量，50 = 一半音量
 * @return ESP_OK 成功，其他值失败
 *
 * @note 一般不要直接调这个函数，应通过 buzzer_command_t 命令队列
 *       让 task_buzzer 来执行，避免多任务并发操作硬件。
 */
esp_err_t buzzer_start(uint32_t freq_hz, uint8_t duty_percent);

/**
 * @brief 停止蜂鸣器（静音）
 *
 * @return ESP_OK 成功，其他值失败
 */
esp_err_t buzzer_stop(void);

/**
 * @brief 蜂鸣器命令 — 描述"怎么响"
 *
 * 填好这个结构体，通过 buzzer_send_command() 丢进队列，
 * task_buzzer 收到后会按参数执行：响 freq_hz → 持续 duration_ms → 自动停。
 */
typedef struct {
    uint32_t freq_hz;       /**< 频率（Hz），填 0 表示静音 */
    uint32_t duration_ms;   /**< 持续时间（毫秒） */
    uint8_t duty_percent;   /**< 音量 0~100 */
} buzzer_command_t;

/**
 * @brief 快捷生成一个标准"嘀"声命令
 *
 * 频率 = 1000Hz，音量 = 50%，你只需指定响多久。
 *
 * @param duration_ms 持续时间（毫秒）
 * @return 填好的 buzzer_command_t
 *
 * 用法：
 * @code
 *   buzzer_command_t cmd = buzzer_make_beep(200);
 *   buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
 * @endcode
 */
buzzer_command_t buzzer_make_beep(uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_BUZZER_DEVICE_H */
