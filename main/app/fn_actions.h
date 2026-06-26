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

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_FN_ACTIONS_H */
