/**
 * @file    translate_app.h
 * @brief   翻译模式 OLED 状态显示 — 纯屏幕层
 * @author  hapever
 * @date    2026-06-27
 *
 * 只负责在 OLED 行 1 显示翻译状态（Wait / OK / ERR）。
 * 翻译触发和 AI 调用由其他模块负责。
 */

#ifndef SMARTKB_TRANSLATE_APP_H
#define SMARTKB_TRANSLATE_APP_H

#include "config.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool translate_is_active(void);
bool translate_get_status(char *buf, size_t buf_size);
bool translate_enter(void);
void translate_exit(void);
void translate_on_result(const char *result);
void translate_on_clip_empty(void);
void translate_on_pc_off(void);
void translate_on_clip_error(void);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_TRANSLATE_APP_H */
