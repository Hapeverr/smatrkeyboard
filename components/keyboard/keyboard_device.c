#include "keyboard_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "driver/gpio.h"

static const char *TAG = "keyboard";

void keyboard_init(void)
{
    gpio_num_t rows[ROW_NUM] = ROW_PINS;
    gpio_config_t row_conf = {
        .pin_bit_mask = 0,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < ROW_NUM; i++) {
        row_conf.pin_bit_mask |= (1ULL << rows[i]);
    }
    ESP_ERROR_CHECK(gpio_config(&row_conf));

    gpio_num_t cols[COL_NUM] = COL_PINS;
    gpio_config_t col_conf = {
        .pin_bit_mask = 0,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < COL_NUM; i++) {
        col_conf.pin_bit_mask |= (1ULL << cols[i]);
    }
    ESP_ERROR_CHECK(gpio_config(&col_conf));

    ESP_LOGI(TAG, "initialized (matrix: %dx%d)", ROW_NUM, COL_NUM);
}
