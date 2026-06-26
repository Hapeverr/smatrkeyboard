/**
 * @file    hid_app.c
 * @brief   HID App 任务 —— 消费者 + 翻译官
 *
 * 角色：从队列收键盘事件 → 维护"当前哪些键按着"的状态矩阵 →
 *       查 keymap 翻译成 HID Usage ID → 组装 6KRO 报告 → 发 USB。
 *
 * 数据流（事件驱动，不是定时轮询）：
 *   xQueueReceive(qhKeyboardHid) → 更新 pressed_matrix
 *     → build_hid_report() → hid_keyboard_report() → TinyUSB → 主机
 *
 * 报告格式：标准 Boot Keyboard 6KRO（1 修饰键字节 + 1 保留字节 + 6 键码槽）
 */

#include "hid_app.h"     /* bsp_system.h → FreeRTOS / config / hid_device */
#include "keymap.h"      /* keymap_get() + keycode_name() + key/modifier macros */
#include "rgb_app.h"     /* rgb_send_command() — set_fn_layer_rgb 使用 */
#include "fn_actions.h"  /* fn_binding_t, fn_bindings[], fn_find_binding() */
#include "translate_app.h"

static const char *TAG = "hid";

/* 调试开关：设为 true 会打印完整 6KRO 报告（每收到一个事件就打印一次）
 * Proteus 仿真阶段打开，量产前关掉 */
static const bool DEBUG_REPORT = false;

/* ========================================================================
 * 核心数据结构：按下状态矩阵
 *
 * pressed_matrix[row][col] = 该物理位置当前是否被按着
 *
 * 为什么需要？keyboard_app 发来的每个事件是独立瞬间（按下/松开），
 * 但 HID 报告需要描述整个键盘"此时此刻"的完整状态。
 * 这个矩阵就是那一份"状态的记忆"。
 *
 * static = 只在本文件可见，外部无法窜改。
 * ======================================================================== */
static bool pressed_matrix[ROW_NUM][COL_NUM];   /* 6×17，102 个 bool */
static bool s_fn_action_since_press;

/* ════════════════════════════════════════════════════════════════════════
 * Fn 层辅助函数
 *
 * Fn 绑定表和回调定义在 fn_actions.c（集中管理，便于扩展）。
 * 本文件只负责：
 *   - 判断 Fn 层是否激活（fn_layer_active）
 *   - 组合基础键 + Fn 替换键（effective_key_for_position）
 * ════════════════════════════════════════════════════════════════════════ */

static bool fn_layer_active(void)
{
    for (uint8_t row = 0; row < ROW_NUM; row++) {
        for (uint8_t col = 0; col < COL_NUM; col++) {
            if (!pressed_matrix[row][col]) {
                continue;
            }

            if (keymap_get(row, col).keycode == KC_FN) {
                return true;
            }
        }
    }

    return false;
}

static smartkb_key_t effective_key_for_position(uint8_t row, uint8_t col)
{
    smartkb_key_t key = keymap_get(row, col);

    if (!fn_layer_active() || key.keycode == KC_FN) {
        return key;
    }

    const fn_binding_t *binding = fn_find_binding(row, col);
    if (binding != NULL) {
        return binding->key;
    }

    return key;
}

/* ════════════════════════════════════════════════════════════════════════
 * HID 报告构建
 * ════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 把 pressed_matrix 翻译成 USB HID 报告
 *
 * 纯函数（不操作硬件、不操作队列），遍历整个矩阵：
 *   1. 修饰键用 |= 叠加（同一时刻可以有多个修饰键被按着）
 *   2. 普通键最多取 6 个（6KRO 限制），按行列扫描顺序先到先得
 *   3. KC_NO（空位）和 KC_FN（Fn 预留）不占 6KRO 槽位
 *
 * @param[out] modifier  修饰键位图（8 bit 各对应一个修饰键）
 * @param[out] keycode   6 个普通键码槽（未填满的槽位 = 0x00 = 松开）
 */
static void build_hid_report(uint8_t *modifier, uint8_t keycode[6])
{
    *modifier = 0;
    memset(keycode, 0, 6);

    uint8_t key_count = 0;

    for (uint8_t row = 0; row < ROW_NUM; row++) {
        for (uint8_t col = 0; col < COL_NUM; col++) {

            if (!pressed_matrix[row][col]) {
                continue;
            }

            smartkb_key_t key = effective_key_for_position(row, col);

            *modifier |= key.modifier;

            if (key.keycode == KC_NO || key.keycode == KC_FN) {
                continue;
            }

            if (key_count < 6) {
                keycode[key_count] = key.keycode;
                key_count++;
            }
        }
    }
}

/* ════════════════════════════════════════════════════════════════════════
 * Fn 指示灯状态机
 * ════════════════════════════════════════════════════════════════════════ */

static void set_fn_layer_rgb(stSchedCtxTdf *ctx, bool active)
{
    if (ctx == NULL || ctx->qhRgbCommand == NULL) {
        return;
    }

    if (active) {
        s_fn_action_since_press = false;
    } else if (s_fn_action_since_press) {
        /* 松 Fn 前已经触发过动作，不要灭灯覆盖 */
        return;
    }

    rgb_command_t cmd = active
        ? rgb_make_solid(rgb_make_color(0, 0, 255), RGB_DEFAULT_BRIGHTNESS)
        : rgb_make_off();
    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

/* ════════════════════════════════════════════════════════════════════════
 * HID 任务入口
 * ════════════════════════════════════════════════════════════════════════ */

/**
 * @brief FreeRTOS HID 任务入口
 *
 * scheduler 在 vSchedStart() 阶段通过 xTaskCreate 启动。
 * 事件驱动（不是定时轮询）：有按键事件才重建报告 + 发送。
 */
void task_hid(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    keyboard_event_t event;
    uint8_t         modifier;
    uint8_t         keycode[6];

    while (1) {
        if (ctx->qhKeyboardHid == NULL) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        if (xQueueReceive(ctx->qhKeyboardHid, &event, pdMS_TO_TICKS(10)) != pdTRUE) {
            continue;
        }

        if (event.row >= ROW_NUM || event.col >= COL_NUM) {
            ESP_LOGW(TAG, "drop invalid key event row=%u col=%u",
                     event.row, event.col);
            continue;
        }

        pressed_matrix[event.row][event.col] = event.pressed;

        smartkb_key_t physical_key = keymap_get(event.row, event.col);
        smartkb_key_t key = effective_key_for_position(event.row, event.col);

        /* Fn 键本身：管理指示灯状态 */
        if (physical_key.keycode == KC_FN) {
            set_fn_layer_rgb(ctx, event.pressed);
        }

        /* Fn 层按下事件 → 执行绑定的本地动作回调 */
        if (event.pressed && fn_layer_active()) {
            const fn_binding_t *binding = fn_find_binding(event.row, event.col);
            if (binding != NULL && binding->action_cb != NULL) {
                binding->action_cb(ctx);
                s_fn_action_since_press = true;
            }
        }

        /* 翻译模式：捕获非 Fn 按键到翻译缓冲区，不进 HID 报告
         * Fn 层动作（如 Fn+T 退出翻译模式）不拦截，未匹配到 Fn 动作的
         * 按键（包括非 Fn 层的普通按键）才写入翻译缓冲区。 */
        if (event.pressed && translate_is_active()
            && physical_key.keycode != KC_FN) {
            bool is_fn_action = false;
            if (fn_layer_active()) {
                const fn_binding_t *binding =
                    fn_find_binding(event.row, event.col);
                if (binding != NULL && binding->action_cb != NULL) {
                    is_fn_action = true;
                }
            }
            if (!is_fn_action) {
                translate_handle_key(event.row, event.col, true, ctx);
                pressed_matrix[event.row][event.col] = false;
            }
        }

        ESP_LOGI(TAG, "[event] row=%u col=%u → %s \"%s\" (HID=0x%02X) modifier=0x%02X",
                 event.row, event.col,
                 event.pressed ? "DOWN" : "UP",
                 keycode_name(key.keycode),
                 key.keycode,
                 key.modifier);

        build_hid_report(&modifier, keycode);

        if (DEBUG_REPORT) {
            ESP_LOGI(TAG, "[report] modifier=0x%02X keys=[%02X %02X %02X %02X %02X %02X] "
                     "\"%s\" \"%s\" \"%s\" \"%s\" \"%s\" \"%s\"",
                     modifier,
                     keycode[0], keycode[1], keycode[2],
                     keycode[3], keycode[4], keycode[5],
                     keycode_name(keycode[0]), keycode_name(keycode[1]),
                     keycode_name(keycode[2]), keycode_name(keycode[3]),
                     keycode_name(keycode[4]), keycode_name(keycode[5]));
        }

        hid_keyboard_report(modifier, keycode);
    }
}
