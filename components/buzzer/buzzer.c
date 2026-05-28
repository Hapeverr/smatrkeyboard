#include "buzzer.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "buzzer";

void buzzer_init(void)
{
    /* Configure LEDC timer. */
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = BUZZER_LEDC_MODE,
        .duty_resolution = BUZZER_LEDC_RES,
        .timer_num       = BUZZER_LEDC_TIMER,
        .freq_hz         = BUZZER_LEDC_FREQ,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    /* Configure LEDC channel. */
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

void task_buzzer(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: receive tone commands, set LEDC duty for beeps */
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
