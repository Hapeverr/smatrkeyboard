/**
 * @file    fn_actions.h
 * @brief   SmartKB Fn 动作回调 + 绑定表
 * @author  hapever
 * @date    2026-06-25
 *
 * Fn 层的所有本地动作（RGB 控制、宏、AI 翻译入口）集中定义于此。
 * hid_app.c 读取绑定表，按行列查找并执行回调。
 */

#ifndef SMARTKB_FN_ACTIONS_H
#define SMARTKB_FN_ACTIONS_H

#include "bsp_system.h"
#include "keymap.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Fn 动作回调签名：接收调度器上下文，执行本地操作 */
typedef void (*fn_action_cb_t)(stSchedCtxTdf *ctx);

/** Fn 绑定条目：物理位置 + Fn 层替换键 + 可选本地动作 */
typedef struct {
    uint8_t         row;
    uint8_t         col;
    smartkb_key_t   key;         /**< Fn 层替换后的键定义；KC_NO = 不发 HID 键 */
    fn_action_cb_t  action_cb;   /**< NULL = 纯 HID 键，无本地动作 */
} fn_binding_t;

/** Fn 绑定表（只读，由 hid_app.c 遍历查找） */
extern const fn_binding_t fn_bindings[];

/** 绑定表条目数 */
extern const uint8_t FN_BINDING_COUNT;

/**
 * @brief 按物理位置查找 Fn 绑定条目
 * @return 找到返回指针，未匹配返回 NULL
 */
const fn_binding_t *fn_find_binding(uint8_t row, uint8_t col);

/**
 * @brief 从 NVS 恢复上次的 RGB 状态（颜色/亮度/效果）并应用
 *
 * 首次上电（NVS 空）使用默认值：粉色 20% 常亮。
 * 应在 task_rgb 启动时调用一次。
 */
void fn_actions_restore_rgb(stSchedCtxTdf *ctx);

/**
 * @brief WebUI / CDC 路径设置 RGB 颜色（找最近调色板色）
 * @param ctx 调度上下文
 * @param r,g,b 目标颜色 0~255
 *
 * 自动匹配 s_color_palette 中最接近的颜色，应用并写入 NVS。
 */
void fn_actions_rgb_set_color(stSchedCtxTdf *ctx, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief WebUI / CDC 路径设置 RGB 效果
 * @param ctx    调度上下文
 * @param effect 目标效果（RGB_EFFECT_SOLID/BLINK/BREATH/OFF）
 */
void fn_actions_rgb_set_effect(stSchedCtxTdf *ctx, rgb_effect_t effect);

/**
 * @brief WebUI / CDC 路径设置 RGB 亮度
 * @param ctx   调度上下文
 * @param level 0~10（映射到内部 10 档亮度表）
 */
void fn_actions_rgb_set_brightness(stSchedCtxTdf *ctx, uint8_t level);

/* ---- OLED 菜单 RGB 页：循环调节 + 读取当前值（apply 自动存 NVS）---- */
void fn_actions_rgb_cycle_color(stSchedCtxTdf *ctx);
void fn_actions_rgb_cycle_effect(stSchedCtxTdf *ctx);
void fn_actions_rgb_bright_up(stSchedCtxTdf *ctx);
void fn_actions_rgb_bright_down(stSchedCtxTdf *ctx);
void fn_actions_rgb_bright_cycle(stSchedCtxTdf *ctx);
uint8_t fn_actions_rgb_get_color_idx(void);
uint8_t fn_actions_rgb_get_bright_idx(void);
uint8_t fn_actions_rgb_get_effect_idx(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_FN_ACTIONS_H */
