/**
 * @file    fn_actions.c
 * @brief   SmartKB Fn 动作回调实现 — RGB 控制 / 宏 / AI 翻译入口
 * @author  hapever
 * @date    2026-06-25
 *
 * 所有 Fn 层的本地动作集中于此。新增动作只需：
 *   1. 写一个 fn_action_cb_t 回调函数
 *   2. 在 fn_bindings[] 中加一行
 */

#include "fn_actions.h"
#include "keymap.h"
#include "rgb_app.h"
#include "cdc_app.h"
#include "translate_app.h"
#include "oled_ui.h"
#include "nvs_flash.h"
#include "nvs.h"

#define NVS_KEY_COLOR_IDX   "rgb_color"
#define NVS_KEY_BRIGHT_IDX  "rgb_bright"
#define NVS_KEY_EFFECT_IDX  "rgb_effect"

static const char *TAG = "fn_actions";

/* ========================================================================
 * RGB 共享状态 —— 供颜色轮换 / 亮度调节 / 效果循环三个动作共用
 * ======================================================================== */

static uint8_t s_brightness_idx = 1;   /* 默认 20% = 51/255，接近旧 32 的观感 */
static uint8_t s_color_idx     = 7;   /* 默认粉色 */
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

/* ========================================================================
 * apply_rgb_state — 从共享状态重建 RGB 命令并发送
 *
 * 颜色轮换/亮度/效果三个动作最终都调这个函数。
 * ======================================================================== */

static void rgb_state_save(void);
static void rgb_state_load(void);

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
    rgb_state_save();
}

/* ════════════════════════════════════════════════════════════════════════
 * NVS 持久化：保存/恢复三个索引
 * ════════════════════════════════════════════════════════════════════════ */

static void rgb_state_save(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_PARTITION_NAME, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }

    nvs_set_u8(h, NVS_KEY_COLOR_IDX,  s_color_idx);
    nvs_set_u8(h, NVS_KEY_BRIGHT_IDX, s_brightness_idx);
    nvs_set_u8(h, NVS_KEY_EFFECT_IDX, s_effect_idx);
    nvs_commit(h);
    nvs_close(h);
}

static void rgb_state_load(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_PARTITION_NAME, NVS_READONLY, &h) != ESP_OK) {
        return;
    }

    uint8_t v;
    if (nvs_get_u8(h, NVS_KEY_COLOR_IDX, &v) == ESP_OK)  s_color_idx     = v % 8;
    if (nvs_get_u8(h, NVS_KEY_BRIGHT_IDX, &v) == ESP_OK) s_brightness_idx = v % 10;
    if (nvs_get_u8(h, NVS_KEY_EFFECT_IDX, &v) == ESP_OK) s_effect_idx    = v % 4;

    nvs_close(h);
}

void fn_actions_restore_rgb(stSchedCtxTdf *ctx)
{
    rgb_state_load();
    apply_rgb_state(ctx);
}

/* ════════════════════════════════════════════════════════════════════════
 * WebUI / CDC 路径入口 —— 更新共享状态后统一走 apply_rgb_state
 * ════════════════════════════════════════════════════════════════════════ */

static uint8_t find_closest_palette_idx(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t  best      = 0;
    uint32_t best_dist = 0xFFFFFFFF;

    for (uint8_t i = 0; i < 8; i++) {
        int dr = (int)r - (int)s_color_palette[i].red;
        int dg = (int)g - (int)s_color_palette[i].green;
        int db = (int)b - (int)s_color_palette[i].blue;
        uint32_t dist = (uint32_t)(dr * dr + dg * dg + db * db);
        if (dist < best_dist) {
            best_dist = dist;
            best      = i;
        }
    }

    return best;
}

void fn_actions_rgb_set_color(stSchedCtxTdf *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    s_color_idx = find_closest_palette_idx(r, g, b);
    apply_rgb_state(ctx);
}

void fn_actions_rgb_set_effect(stSchedCtxTdf *ctx, rgb_effect_t effect)
{
    for (uint8_t i = 0; i < 4; i++) {
        if (s_effect_cycle[i] == effect) {
            s_effect_idx = i;
            break;
        }
    }
    apply_rgb_state(ctx);
}

void fn_actions_rgb_set_brightness(stSchedCtxTdf *ctx, uint8_t level)
{
    /* WebUI 发 0~10，映射到内部 0~9 */
    if (level > 10) {
        level = 10;
    }
    s_brightness_idx = (level * 9U) / 10U;
    apply_rgb_state(ctx);
}

/* ---- OLED 菜单 RGB 页接口（复用共享状态，apply_rgb_state 自动存 NVS）---- */

void fn_actions_rgb_cycle_color(stSchedCtxTdf *ctx)
{
    s_color_idx = (s_color_idx + 1) % 8;
    apply_rgb_state(ctx);
}

void fn_actions_rgb_cycle_effect(stSchedCtxTdf *ctx)
{
    s_effect_idx = (s_effect_idx + 1) % 4;
    apply_rgb_state(ctx);
}

void fn_actions_rgb_bright_up(stSchedCtxTdf *ctx)
{
    if (s_brightness_idx < 9) {
        s_brightness_idx++;
    }
    apply_rgb_state(ctx);
}

void fn_actions_rgb_bright_down(stSchedCtxTdf *ctx)
{
    if (s_brightness_idx > 0) {
        s_brightness_idx--;
    }
    apply_rgb_state(ctx);
}

void fn_actions_rgb_bright_cycle(stSchedCtxTdf *ctx)
{
    s_brightness_idx = (s_brightness_idx + 1) % 10;
    apply_rgb_state(ctx);
}

uint8_t fn_actions_rgb_get_color_idx(void)  { return s_color_idx; }
uint8_t fn_actions_rgb_get_bright_idx(void) { return s_brightness_idx; }
uint8_t fn_actions_rgb_get_effect_idx(void) { return s_effect_idx; }

/* ========================================================================
 * Fn 动作回调函数（每个函数 = 一个 Fn 本地动作）
 * ======================================================================== */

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

/* ---- VibeCoding prompt shortcuts ---- */

static void fn_action_prompt1(stSchedCtxTdf *ctx)
{
    cdc_app_send_prompt(ctx, 1);
    ESP_LOGI(TAG, "Fn+9: VibeCoding prompt 1");
}

static void fn_action_prompt2(stSchedCtxTdf *ctx)
{
    cdc_app_send_prompt(ctx, 2);
    ESP_LOGI(TAG, "Fn+0: VibeCoding prompt 2");
}

static void fn_action_prompt3(stSchedCtxTdf *ctx)
{
    cdc_app_send_prompt(ctx, 3);
    ESP_LOGI(TAG, "Fn+F10: VibeCoding prompt 3");
}

/* ---- AI 翻译动作（Fn+C / Fn+T）---- */

static void fn_action_explain_code(stSchedCtxTdf *ctx)
{
    if (!translate_enter()) {
        return;
    }
    cdc_app_send_clip_action(ctx, AI_ACTION_EXPLAIN_CODE);
    ESP_LOGI(TAG, "Fn+C: explain code triggered");
}

static void fn_action_translate_mode(stSchedCtxTdf *ctx)
{
    /* Fn+T: 剪贴板翻译，忙时忽略重复触发 */
    if (!translate_enter()) {
        return;
    }
    cdc_app_send_clip(ctx);
    ESP_LOGI(TAG, "Fn+T: clipboard translate triggered");
}

static void fn_action_ai_chat(stSchedCtxTdf *ctx)
{
    if (!translate_enter()) {
        return;
    }
    cdc_app_send_clip_action(ctx, AI_ACTION_CHAT);
    ESP_LOGI(TAG, "Fn+Q: AI chat triggered");
}

static void fn_action_summarize_text(stSchedCtxTdf *ctx)
{
    if (!translate_enter()) {
        return;
    }
    cdc_app_send_clip_action(ctx, AI_ACTION_SUMMARIZE_TEXT);
    ESP_LOGI(TAG, "Fn+A: summarize text triggered");
}

/* ---- OLED 菜单导航（投递按键给 astra launcher，均 KC_NO 不发 HID）---- */

static void fn_action_menu_up(stSchedCtxTdf *ctx)
{
    (void)ctx;
    oled_ui_key(OLED_UI_KEY_UP);
}

static void fn_action_menu_down(stSchedCtxTdf *ctx)
{
    (void)ctx;
    oled_ui_key(OLED_UI_KEY_DOWN);
}

static void fn_action_menu_enter(stSchedCtxTdf *ctx)
{
    (void)ctx;
    oled_ui_key(OLED_UI_KEY_ENTER);
}

static void fn_action_menu_back(stSchedCtxTdf *ctx)
{
    (void)ctx;
    oled_ui_key(OLED_UI_KEY_BACK);
}

/* ========================================================================
 * Fn 绑定表 —— 新增动作只需在这里加一行
 *
 * 格式：{row, col, {HID_keycode, modifier}, action_cb}
 *   action_cb == NULL  → 纯 HID 键
 *   action_cb != NULL  → 本地动作（HID 键填 KC_NO）
 * ======================================================================== */

const fn_binding_t fn_bindings[] = {
    /* 方向键区 HID 键 */
    {5, 14, {KC_HOME,     0}, NULL},
    {5, 16, {KC_END,      0}, NULL},
    {4, 14, {KC_PAGEUP,   0}, NULL},

    /* OLED 菜单导航（Fn+M/↑/↓/Enter，KC_NO 不发 HID）*/
    {4, 7,  {KC_NO, 0}, fn_action_menu_back},   /* Fn+M     返回上级 */
    {4, 15, {KC_NO, 0}, fn_action_menu_up},     /* Fn+↑     上移 */
    {5, 15, {KC_NO, 0}, fn_action_menu_down},   /* Fn+↓     下移 */
    {3, 12, {KC_NO, 0}, fn_action_menu_enter},  /* Fn+Enter 进入 */

    /* 数字行：RGB 固定动作 */
    {1, 1,  {KC_NO, 0}, fn_action_rgb_off},
    {1, 2,  {KC_NO, 0}, fn_action_rgb_solid_blue},
    {1, 3,  {KC_NO, 0}, fn_action_rgb_breath_green},

    /* 数字行：RGB 可变动作 */
    {1, 4,  {KC_NO, 0}, fn_action_color_cycle},      /* Fn+4  颜色轮换 */
    {1, 8,  {KC_NO, 0}, fn_action_effect_cycle},     /* Fn+8  效果循环 */

    /* VibeCoding prompt shortcuts */
    {1, 9,  {KC_NO, 0}, fn_action_prompt1},  /* Fn+9 */
    {1, 10, {KC_NO, 0}, fn_action_prompt2},  /* Fn+0 */
    {0, 10, {KC_NO, 0}, fn_action_prompt3},  /* Fn+F10 */

    /* 翻译动作 */
    {2, 1,  {KC_NO, 0}, fn_action_ai_chat},            /* Fn+Q  AI 对话 */
    {3, 1,  {KC_NO, 0}, fn_action_summarize_text},     /* Fn+A  总结文本 */
    {4, 3,  {KC_NO, 0}, fn_action_explain_code},       /* Fn+C  解释代码 */
    {2, 5,  {KC_NO, 0}, fn_action_translate_mode},     /* Fn+T  翻译 */

    /* 加减号：亮度调节 */
    {1, 11, {KC_NO, 0}, fn_action_brightness_down},  /* Fn+-  减暗 */
    {1, 12, {KC_NO, 0}, fn_action_brightness_up},    /* Fn+=  增亮 */
};

const uint8_t FN_BINDING_COUNT = sizeof(fn_bindings) / sizeof(fn_bindings[0]);

/* ========================================================================
 * 查找函数
 * ======================================================================== */

const fn_binding_t *fn_find_binding(uint8_t row, uint8_t col)
{
    for (uint8_t i = 0; i < FN_BINDING_COUNT; i++) {
        if (fn_bindings[i].row == row && fn_bindings[i].col == col) {
            return &fn_bindings[i];
        }
    }
    return NULL;
}
