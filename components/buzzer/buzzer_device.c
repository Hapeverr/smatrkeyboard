#include "buzzer_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include <inttypes.h>

static const char *TAG = "buzzer";

#define BUZZER_DEFAULT_DUTY_PERCENT 50U
#define BUZZER_DUTY_PERCENT_MAX     100U

void buzzer_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = BUZZER_LEDC_MODE,
        .duty_resolution = BUZZER_LEDC_RES,
        .timer_num       = BUZZER_LEDC_TIMER,
        .freq_hz         = BUZZER_LEDC_FREQ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .gpio_num   = BUZZER_GPIO,
        .speed_mode = BUZZER_LEDC_MODE,
        .channel    = BUZZER_LEDC_CH,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = BUZZER_LEDC_TIMER,
        .duty       = 0,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));

    ESP_LOGI(TAG, "initialized (LEDC timer %d, GPIO %d)",
             BUZZER_LEDC_TIMER, BUZZER_GPIO);
}

esp_err_t buzzer_start(uint32_t freq_hz, uint8_t duty_percent)
{
    if (freq_hz == 0) {
        return buzzer_stop();
    }

    if (duty_percent > BUZZER_DUTY_PERCENT_MAX) {
        duty_percent = BUZZER_DUTY_PERCENT_MAX;
    }

    esp_err_t err = ledc_set_freq(BUZZER_LEDC_MODE, BUZZER_LEDC_TIMER, freq_hz);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set freq failed: %"PRIu32" Hz (%s)",
                 freq_hz, esp_err_to_name(err));
        return err;
    }

    const uint32_t max_duty = (1U << BUZZER_LEDC_RES) - 1U;
    const uint32_t duty = (max_duty * duty_percent) / BUZZER_DUTY_PERCENT_MAX;

    err = ledc_set_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CH, duty);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set duty failed: %"PRIu32" (%s)",
                 duty, esp_err_to_name(err));
        return err;
    }

    err = ledc_update_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CH);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "update duty failed (%s)", esp_err_to_name(err));
    }

    return err;
}

esp_err_t buzzer_stop(void)
{
    esp_err_t err = ledc_set_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CH, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set off duty failed (%s)", esp_err_to_name(err));
        return err;
    }

    err = ledc_update_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CH);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "update off duty failed (%s)", esp_err_to_name(err));
    }

    return err;
}

buzzer_command_t buzzer_make_beep(uint32_t duration_ms)
{
    return (buzzer_command_t) {
        .freq_hz = BUZZER_LEDC_FREQ,
        .duration_ms = duration_ms,
        .duty_percent = BUZZER_DEFAULT_DUTY_PERCENT,
    };
}
