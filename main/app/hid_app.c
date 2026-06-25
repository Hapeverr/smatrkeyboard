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

/* ========================================================================
 * Fn 动作回调机制
 *
 * 每个 Fn 绑定可以直接挂一个回调函数（fn_action_cb_t）。
 * action_cb == NULL  → 纯 HID 键（如 Home/PgUp），只发键码
 * action_cb != NULL  → 本地动作（如 RGB 控制），走回调
 *
 * 新增动作只需：① 写一个回调函数  ② 在 s_fn_bindings[] 加一行
 * ======================================================================== */

typedef void (*fn_action_cb_t)(stSchedCtxTdf *ctx);

typedef struct {
    uint8_t         row;
    uint8_t         col;
    smartkb_key_t   key;         /* Fn 层替换后的键定义；KC_NO = 不发 HID 键 */
    fn_action_cb_t  action_cb;   /* NULL = 纯 HID 键，无本地动作 */
} fn_binding_t;

/* ════════════════════════════════════════════════════════════════════════
 * RGB 共享状态 —— 供颜色轮换 / 亮度调节 / 效果循环三个动作共用
 * ════════════════════════════════════════════════════════════════════════ */

static uint8_t s_brightness_idx = 1;   /* 默认 20% = 51/255，接近旧 32 的观感 */
static uint8_t s_color_idx     = 0;   /* 当前颜色在 s_color_palette[] 的下标 */
static uint8_t s_effect_idx    = 0;   /* 当前效果在 s_effect_cycle[] 的下标 */

/* 亮度 10 档：10% 20% … 100%，映射到 0~255 */
static const uint8_t BRIGHTNESS_TABLE[10] = {
    25, 51, 77, 102, 128, 153, 179, 204, 230, 255
};

/* 8 色调色板（Fn+4 按一次切一个） */
static const rgb_color_t s_color_palette[8] = {
    {255,   0,   0},   /* 红 */
    {255, 255, 255},   /* 白 */
    {255,   0, 255},   /* 紫 */
    {255, 255,   0},   /* 黄 */
    {  0, 255,   0},   /* 绿 */
    {  0, 255, 255},   /* 青 */
    {  0,   0, 255},   /* 蓝 */
    {255,   0, 128},   /* 粉 */
};

/* 效果循环表（Fn+8 按一次切一个） */
static const rgb_effect_t s_effect_cycle[4] = {
    RGB_EFFECT_SOLID,
    RGB_EFFECT_BLINK,
    RGB_EFFECT_BREATH,
    RGB_EFFECT_OFF,
};

/* ════════════════════════════════════════════════════════════════════════
 * apply_rgb_state — 从共享状态重建 RGB 命令并发送
 *
 * 颜色轮换/亮度/效果三个动作最终都调这个函数。
 * 必须定义在回调函数之前，因为回调函数会调用它。
 * ════════════════════════════════════════════════════════════════════════ */

static void apply_rgb_state(stSchedCtxTdf *ctx)
{
    if (ctx == NULL || ctx->qhRgbCommand == NULL) {
        return;
    }

    uint8_t      b = BRIGHTNESS_TABLE[s_brightness_idx];
    rgb_color_t  c = s_color_palette[s_color_idx];
    rgb_effect_t e = s_effect_cycle[s_effect_idx];
    rgb_command_t cmd;

    switch (e) {
    case RGB_EFFECT_SOLID:
        cmd = rgb_make_solid(c, b);
        break;
    case RGB_EFFECT_BLINK:
        cmd = rgb_make_blink(c, b, RGB_DEFAULT_EFFECT_PERIOD_MS, 0);
        break;
    case RGB_EFFECT_BREATH:
        cmd = rgb_make_breath(c, b, RGB_DEFAULT_EFFECT_PERIOD_MS, 0);
        break;
    case RGB_EFFECT_OFF:
    default:
        cmd = rgb_make_off();
        break;
    }

    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

/* ════════════════════════════════════════════════════════════════════════
 * Fn 动作回调函数（每个函数 = 一个 Fn 本地动作）
 *
 * 必须定义在 s_fn_bindings[] 之前，因为数组会取函数地址。
 * ════════════════════════════════════════════════════════════════════════ */

/* ---- 原有固定 RGB 动作（Fn+1/2/3，不修改共享状态） ---- */

static void fn_action_rgb_off(stSchedCtxTdf *ctx)
{
    rgb_command_t cmd = rgb_make_off();
    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

static void fn_action_rgb_solid_blue(stSchedCtxTdf *ctx)
{
    rgb_command_t cmd = rgb_make_solid(rgb_make_color(0, 0, 255),
                                        RGB_DEFAULT_BRIGHTNESS);
    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

static void fn_action_rgb_breath_green(stSchedCtxTdf *ctx)
{
    rgb_command_t cmd = rgb_make_breath(rgb_make_color(0, 255, 80),
                                         RGB_DEFAULT_BRIGHTNESS,
                                         RGB_DEFAULT_EFFECT_PERIOD_MS, 0);
    (void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
}

/* ---- 新增可变 RGB 动作（Fn+4/Fn+8/Fn+F11/Fn+F12，操作共享状态） ---- */

static void fn_action_color_cycle(stSchedCtxTdf *ctx)
{
    s_color_idx = (s_color_idx + 1) % 8;
    apply_rgb_state(ctx);
}

static void fn_action_brightness_up(stSchedCtxTdf *ctx)
{
    if (s_brightness_idx < 9) {
        s_brightness_idx++;
    }
    apply_rgb_state(ctx);
}

static void fn_action_brightness_down(stSchedCtxTdf *ctx)
{
    if (s_brightness_idx > 0) {
        s_brightness_idx--;
    }
    apply_rgb_state(ctx);
}

static void fn_action_effect_cycle(stSchedCtxTdf *ctx)
{
    s_effect_idx = (s_effect_idx + 1) % 4;
    apply_rgb_state(ctx);
}

/* ---- 宏动作预留 ---- */

static void fn_action_macro1(stSchedCtxTdf *ctx)
{
    (void)ctx;
    ESP_LOGI(TAG, "macro action 1 reserved");
}

static void fn_action_macro2(stSchedCtxTdf *ctx)
{
    (void)ctx;
    ESP_LOGI(TAG, "macro action 2 reserved");
}

/* ════════════════════════════════════════════════════════════════════════
 * Fn 绑定表 —— 新增动作只需在这里加一行
 *
 * 格式：{row, col, {HID_keycode, modifier}, action_cb}
 *   action_cb == NULL  → 纯 HID 键
 *   action_cb != NULL  → 本地动作（HID 键填 KC_NO）
 *
 * 必须定义在 find_fn_binding() 之前。
 * ════════════════════════════════════════════════════════════════════════ */

static const fn_binding_t s_fn_bindings[] = {
    /* 方向键区 HID 键 */
    {5, 14, {KC_HOME,     0}, NULL},
    {5, 15, {KC_PAGEDOWN, 0}, NULL},
    {5, 16, {KC_END,      0}, NULL},
    {4, 14, {KC_PAGEUP,   0}, NULL},

    /* 数字行：RGB 固定动作 */
    {1, 1,  {KC_NO, 0}, fn_action_rgb_off},
    {1, 2,  {KC_NO, 0}, fn_action_rgb_solid_blue},
    {1, 3,  {KC_NO, 0}, fn_action_rgb_breath_green},

    /* 数字行：RGB 可变动作 */
    {1, 4,  {KC_NO, 0}, fn_action_color_cycle},      /* Fn+4  颜色轮换 */
    {1, 8,  {KC_NO, 0}, fn_action_effect_cycle},     /* Fn+8  效果循环 */

    /* 数字行：宏预留 */
    {1, 9,  {KC_NO, 0}, fn_action_macro1},
    {1, 10, {KC_NO, 0}, fn_action_macro2},

    /* F 区：亮度调节 */
    {0, 11, {KC_NO, 0}, fn_action_brightness_up},    /* Fn+F11  增亮 */
    {0, 12, {KC_NO, 0}, fn_action_brightness_down},  /* Fn+F12  减暗 */
};

/* ════════════════════════════════════════════════════════════════════════
 * Fn 层辅助函数（依赖 s_fn_bindings[]，定义必须在其后）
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
            const fn_binding_t *binding = find_fn_binding(event.row, event.col);
            if (binding != NULL && binding->action_cb != NULL) {
                binding->action_cb(ctx);
                s_fn_action_since_press = true;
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
