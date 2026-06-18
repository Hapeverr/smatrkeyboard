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
#include "rgb_app.h"

static const char *TAG = "hid";

/* 调试开关：设为 true 会打印完整 6KRO 报告（每收到一个事件就打印一次）
 * Proteus 仿真阶段打开，量产前关掉 */
static const bool DEBUG_REPORT = true;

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

typedef enum {
    SMARTKB_ACTION_NONE = 0,
    SMARTKB_ACTION_RGB_OFF,
    SMARTKB_ACTION_RGB_LAYER,
    SMARTKB_ACTION_RGB_BREATH,
    SMARTKB_ACTION_MACRO_1,
    SMARTKB_ACTION_MACRO_2,
} smartkb_action_t;

typedef struct {
    uint8_t row;
    uint8_t col;
    smartkb_key_t key;
    smartkb_action_t action;
} fn_binding_t;

static const fn_binding_t s_fn_bindings[] = {
    {5, 14, {KC_HOME, 0}, SMARTKB_ACTION_NONE},
    {5, 15, {KC_PAGEDOWN, 0}, SMARTKB_ACTION_NONE},
    {5, 16, {KC_END, 0}, SMARTKB_ACTION_NONE},
    {4, 14, {KC_PAGEUP, 0}, SMARTKB_ACTION_NONE},
    {1, 1, {KC_NO, 0}, SMARTKB_ACTION_RGB_OFF},
    {1, 2, {KC_NO, 0}, SMARTKB_ACTION_RGB_LAYER},
    {1, 3, {KC_NO, 0}, SMARTKB_ACTION_RGB_BREATH},
    {1, 9, {KC_NO, 0}, SMARTKB_ACTION_MACRO_1},
    {1, 10, {KC_NO, 0}, SMARTKB_ACTION_MACRO_2},
};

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

static const fn_binding_t *find_fn_binding(uint8_t row, uint8_t col)
{
    for (uint8_t i = 0; i < sizeof(s_fn_bindings) / sizeof(s_fn_bindings[0]); i++) {
        if (s_fn_bindings[i].row == row && s_fn_bindings[i].col == col) {
            return &s_fn_bindings[i];
        }
    }

    return NULL;
}

static smartkb_key_t effective_key_for_position(uint8_t row, uint8_t col)
{
    smartkb_key_t key = keymap_get(row, col);

    if (!fn_layer_active() || key.keycode == KC_FN) {
        return key;
    }

    const fn_binding_t *binding = find_fn_binding(row, col);
    if (binding != NULL) {
        return binding->key;
    }

    return key;
}

static void send_rgb_feedback(stSchedCtxTdf *ctx, smartkb_action_t action)
{
    if (ctx == NULL || ctx->qhRgbCommand == NULL) {
        return;
    }

    rgb_command_t cmd;
    switch (action) {
    case SMARTKB_ACTION_RGB_OFF:
        cmd = rgb_make_off();
        break;
    case SMARTKB_ACTION_RGB_LAYER:
        cmd = rgb_make_solid(rgb_make_color(0, 0, 255), RGB_DEFAULT_BRIGHTNESS);
        break;
    case SMARTKB_ACTION_RGB_BREATH:
        cmd = rgb_make_breath(rgb_make_color(0, 255, 80),
                              RGB_DEFAULT_BRIGHTNESS,
                              RGB_DEFAULT_EFFECT_PERIOD_MS,
                              0);
        break;
    default:
        return;
    }

    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

static void run_fn_action(stSchedCtxTdf *ctx, smartkb_action_t action)
{
    switch (action) {
    case SMARTKB_ACTION_RGB_OFF:
    case SMARTKB_ACTION_RGB_LAYER:
    case SMARTKB_ACTION_RGB_BREATH:
        send_rgb_feedback(ctx, action);
        s_fn_action_since_press = true;
        break;
    case SMARTKB_ACTION_MACRO_1:
    case SMARTKB_ACTION_MACRO_2:
        ESP_LOGI(TAG, "macro action %d reserved", (int)action);
        break;
    default:
        break;
    }
}

static void set_fn_layer_rgb(stSchedCtxTdf *ctx, bool active)
{
    if (ctx == NULL || ctx->qhRgbCommand == NULL) {
        return;
    }

    if (active) {
        s_fn_action_since_press = false;
    } else if (s_fn_action_since_press) {
        return;
    }

    rgb_command_t cmd = active
        ? rgb_make_solid(rgb_make_color(0, 0, 255), RGB_DEFAULT_BRIGHTNESS)
        : rgb_make_off();
    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

/* ========================================================================
 * build_hid_report — 把 pressed_matrix 翻译成 USB HID 报告
 *
 * 纯函数（不操作硬件、不操作队列），遍历整个矩阵：
 *   1. 修饰键用 |= 叠加（同一时刻可以有多个修饰键被按着）
 *   2. 普通键最多取 6 个（6KRO 限制），按行列扫描顺序先到先得
 *   3. KC_NO（空位）和 KC_FN（Fn 预留）不占 6KRO 槽位
 *
 * @param[out] modifier  修饰键位图（8 bit 各对应一个修饰键）
 * @param[out] keycode   6 个普通键码槽（未填满的槽位 = 0x00 = 松开）
 * ======================================================================== */
static void build_hid_report(uint8_t *modifier, uint8_t keycode[6])
{
    /* 先清零，因为后面用 |= 和赋值叠加——不清零旧值会污染新报告 */
    *modifier = 0;
    memset(keycode, 0, 6);

    uint8_t key_count = 0;   /* 已填入 keycode[] 的普通键数量，最大 6 */

    /* 遍历全部 6×17 = 102 个物理位置 */
    for (uint8_t row = 0; row < ROW_NUM; row++) {
        for (uint8_t col = 0; col < COL_NUM; col++) {

            /* 这个位置没被按着？跳过 */
            if (!pressed_matrix[row][col]) {
                continue;
            }

            /* 查键映射表：物理坐标 → {HID Usage ID, 修饰键位} */
            smartkb_key_t key = effective_key_for_position(row, col);

            /* 修饰键用 |= 叠加——不能直接用 =，否则后扫到的会把前面的覆盖 */
            *modifier |= key.modifier;

            /* KC_NO = 空位（没装轴），KC_FN = Fn 占位（第一版不发键码）
             * 两者都不占用 6KRO 槽位 */
            if (key.keycode == KC_NO || key.keycode == KC_FN) {
                continue;
            }

            /* 6KRO 限制：超过 6 个普通键同时按下时，只取前 6 个
             * （按行列扫描顺序先碰到的），后面的静默截断 */
            if (key_count < 6) {
                keycode[key_count] = key.keycode;   /* 填键码 */
                key_count++;
            }
        }
    }
}

/**
 * @brief FreeRTOS HID 任务入口
 *
 * scheduler 在 vSchedStart() 阶段通过 xTaskCreate 启动。
 * 事件驱动（不是定时轮询）：有按键事件才重建报告 + 发送。
 */
void task_hid(void *pvParameters)
{
    /* 拆包裹：void * → stSchedCtxTdf *，取出所有队列句柄 */
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    keyboard_event_t event;        /* 从队列收的单个按键事件 */
    uint8_t         modifier;      /* 修饰键位图，传给 hid_keyboard_report() */
    uint8_t         keycode[6];    /* 6 个键码槽，传给 hid_keyboard_report()   */

    while (1) {
        /* 防御：队列句柄为空？（理论上不会，防御性编程） */
        if (ctx->qhKeyboardHid == NULL) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        /* 阻塞等待键盘事件，超时 10ms
         * 为什么是阻塞（10ms）而不是非阻塞（0）？
         * keyboard_app 是生产者——没事件就算了；hid_app 是消费者——应该等数据
         * 而不是忙轮询烧 CPU。10ms 超时只是个无副作用的心跳 */
        if (xQueueReceive(ctx->qhKeyboardHid, &event, pdMS_TO_TICKS(10)) != pdTRUE) {
            continue;   /* 10ms 内没收到事件 → 回到 while 顶部继续等 */
        }

        /* 防御：收到的坐标合法吗？不合法就打 warning 丢弃 */
        if (event.row >= ROW_NUM || event.col >= COL_NUM) {
            ESP_LOGW(TAG, "drop invalid key event row=%u col=%u",
                     event.row, event.col);
            continue;
        }

        /* ★ 核心操作：更新按下状态矩阵
         * 一次只改一个位置——pressed = true 记录按下，false 抹掉松开
         * 用 = 赋值，不是 |=，因为状态是确定性的 */
        pressed_matrix[event.row][event.col] = event.pressed;

        /* 查键映射，获取可读键名（调试日志用） */
        smartkb_key_t physical_key = keymap_get(event.row, event.col);
        smartkb_key_t key = effective_key_for_position(event.row, event.col);

        if (physical_key.keycode == KC_FN) {
            set_fn_layer_rgb(ctx, event.pressed);
        }

        if (event.pressed && fn_layer_active()) {
            const fn_binding_t *binding = find_fn_binding(event.row, event.col);
            if (binding != NULL && binding->action != SMARTKB_ACTION_NONE) {
                run_fn_action(ctx, binding->action);
            }
        }

        /* ---- 调试日志：Proteus 仿真时队友在 Virtual Terminal 上看 UART0 输出 ---- */
        ESP_LOGI(TAG, "[event] row=%u col=%u → %s \"%s\" (HID=0x%02X) modifier=0x%02X",
                 event.row, event.col,
                 event.pressed ? "DOWN" : "UP",
                 keycode_name(key.keycode),   /* "A" / "Enter" / "--" / "Fn" */
                 key.keycode,                  /* 0x04 / 0x28 / ...             */
                 key.modifier);               /* 0x00 / 0x01(MOD_LCTRL) / ...  */

        /* 根据最新的状态矩阵，整体重建 HID 报告（不是增量更新） */
        build_hid_report(&modifier, keycode);

        /* 调试：打印完整 6KRO 报告，方便队友验证"按 A 确实出了 A" */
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

        /* 发 USB 报告：内部检查 tud_hid_ready()，USB 忙就静默丢弃
         * 下一个事件到来时自然会重试，app 层不用管重试逻辑 */
        hid_keyboard_report(modifier, keycode);
    }
}
