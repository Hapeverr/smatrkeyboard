#ifndef SMARTKB_OLED_UI_INTERNAL_H
#define SMARTKB_OLED_UI_INTERNAL_H

/*
 * oled_ui 内部共享头（仅 oled_ui.cpp / oled_ui_pages.cpp 使用，C++）。
 * 定义 UI 状态机模式、全局状态、各自绘页面的渲染/按键入口。
 */

#include "config.h"   /* stSchedCtxTdf */

enum UiMode {
    UI_OVERVIEW = 0,  /* 总览页（默认，自绘） */
    UI_MENU,          /* 主菜单（astra 动画） */
    UI_RGB,           /* RGB 配置页（自绘） */
    UI_POSE,          /* Pose 配置页（自绘） */
    UI_SYS,           /* 系统信息页（自绘，只读） */
};

extern UiMode         g_ui_mode;
extern stSchedCtxTdf *g_ui_ctx;

void ui_set_mode(UiMode m);

/* 自绘页面（oled_ui_pages.cpp）：render 每帧调用，key 处理一次导航键 */
void page_overview_render(void);
void page_rgb_render(void);
void page_rgb_key(int key);
void page_pose_render(void);
void page_pose_key(int key);
void page_sys_render(void);
void page_sys_key(int key);

#endif /* SMARTKB_OLED_UI_INTERNAL_H */
