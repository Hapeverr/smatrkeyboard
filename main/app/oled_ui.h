#ifndef SMARTKB_OLED_UI_H
#define SMARTKB_OLED_UI_H

/*
 * oled_ui —— astra OLED UI 的 C 接口层。
 *
 * astra 框架是 C++，SmartKB 的 app 层（display_app 等）是 C，
 * 这一层用 extern "C" 把 astra 的初始化与渲染暴露给 C 调用。
 *
 * 阶段1（当前）：只验证「u8g2 绘图 -> 现有 esp_lcd_panel 刷屏」这座桥是否通，
 * 因此只提供 init + 画一帧测试图形。astra 的菜单/动画留到后续阶段接入。
 */

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化 astra UI（注入 SmartKbHAL + 建菜单）。ctx=调度上下文，须在 display_init() 之后调用。 */
void oled_ui_init(void *ctx);

/* 每帧调用一次：驱动 astra launcher（渲染菜单 + 动画 + 处理按键）。 */
void oled_ui_tick(void);

/* astra 导航键（值与 astra key::KEY_INDEX 对齐：UP/DOWN/ENTER/BACK）。 */
enum {
    OLED_UI_KEY_UP = 0,
    OLED_UI_KEY_DOWN,
    OLED_UI_KEY_ENTER,
    OLED_UI_KEY_BACK,
};

/* 由键盘 Fn 动作调用，向菜单投递一次按键（下一帧 keyScan 消费）。 */
void oled_ui_key(int key);

#ifdef __cplusplus
}
#endif

#endif /* SMARTKB_OLED_UI_H */
