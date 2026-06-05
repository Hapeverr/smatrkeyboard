/**
 * @file    keyboard_device.c
 * @brief   SmartKB 键盘矩阵扫描驱动实现 — 6×16 矩阵，逐行扫描
 *
 * 核心算法来自 STM32 项目 key_app.c 的 XOR 三连：
 *   key_down  = key_val & (key_val ^ key_old)
 *   key_up    = ~key_val & (key_val ^ key_old)
 *   key_old   = key_val
 *
 * 消抖策略：不逐键计数 — 5ms 扫描间隔已超过典型机械抖动（~2ms），
 * 下次扫描时电平已稳定。
 */

#include "keyboard_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include <string.h>

static const char *TAG = "keyboard";

/* ---- 内部状态 ----------------------------------------------------------- */

#define MAX_EVENTS_PER_SCAN  16   /* 单次扫描最大事件数，安全上限 */

static uint16_t key_val[ROW_NUM];             /* 本次扫描的列 bitmap */
static uint16_t key_old[ROW_NUM];            /* 上次扫描的列 bitmap */
static keyboard_event_t pending[MAX_EVENTS_PER_SCAN];
static uint8_t pending_cnt;

/* ---- GPIO 初始化 -------------------------------------------------------- */

void keyboard_init(void)
{
    /* 行引脚 — 推挽输出 */
    gpio_num_t rows[ROW_NUM] = ROW_PINS;
    gpio_config_t row_cfg = {
        .pin_bit_mask = 0,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < ROW_NUM; i++) {
        row_cfg.pin_bit_mask |= (1ULL << rows[i]);
    }
    ESP_ERROR_CHECK(gpio_config(&row_cfg));

    /* 初始化所有行为高电平（不激活） */
    for (int i = 0; i < ROW_NUM; i++) {
        ESP_ERROR_CHECK(gpio_set_level(rows[i], 1));
    }

    /* 列引脚 — 输入 + 内部上拉 */
    gpio_num_t cols[COL_NUM] = COL_PINS;
    gpio_config_t col_cfg = {
        .pin_bit_mask = 0,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    for (int i = 0; i < COL_NUM; i++) {
        col_cfg.pin_bit_mask |= (1ULL << cols[i]);
    }
    ESP_ERROR_CHECK(gpio_config(&col_cfg));

    memset(key_val, 0, sizeof(key_val));
    memset(key_old, 0, sizeof(key_old));

    ESP_LOGI(TAG, "initialized (%d rows × %d cols)", ROW_NUM, COL_NUM);
}

/* ---- 矩阵扫描 ------------------------------------------------------------ */

void keyboard_scan(void)
{
    gpio_num_t rows[ROW_NUM] = ROW_PINS;
    gpio_num_t cols[COL_NUM] = COL_PINS;

    pending_cnt = 0;

    /* Phase 1 — 逐行扫描，读列 */
    for (int r = 0; r < ROW_NUM; r++) {
        /* 拉低当前行（激活） */
        gpio_set_level(rows[r], 0);

        /* 读所有列 — bit=1 表示按下（列被拉低） */
        key_val[r] = 0;
        for (int c = 0; c < COL_NUM; c++) {
            if (gpio_get_level(cols[c]) == 0) {
                key_val[r] |= (1 << c);
            }
        }

        /* 恢复当前行（释放） */
        gpio_set_level(rows[r], 1);
    }

    /* Phase 2 — XOR 检测 key_down / key_up（跟 STM32 一模一样） */
    for (int r = 0; r < ROW_NUM; r++) {
        uint16_t changed  = key_val[r] ^ key_old[r];
        uint16_t pressed  = key_val[r] & changed;        /* key_down  */
        uint16_t released = (~key_val[r]) & changed;     /* key_up    */

        for (int c = 0; c < COL_NUM; c++) {
            if (pressed & (1 << c)) {
                pending[pending_cnt].row    = r;
                pending[pending_cnt].col    = c;
                pending[pending_cnt].pressed = true;
                pending_cnt++;
            } else if (released & (1 << c)) {
                pending[pending_cnt].row    = r;
                pending[pending_cnt].col    = c;
                pending[pending_cnt].pressed = false;
                pending_cnt++;
            }

            if (pending_cnt >= MAX_EVENTS_PER_SCAN) {
                /* 安全上限 — 极端情况（所有键同时变化）不会溢出 */
                goto done;
            }
        }

        key_old[r] = key_val[r];
    }

done:
    return;
}

/* ---- 事件获取 ------------------------------------------------------------ */

uint8_t keyboard_get_events(keyboard_event_t *events, uint8_t max_events)
{
    uint8_t n = (pending_cnt < max_events) ? pending_cnt : max_events;
    memcpy(events, pending, n * sizeof(keyboard_event_t));
    pending_cnt = 0;   /* 取走即清空 */
    return n;
}
