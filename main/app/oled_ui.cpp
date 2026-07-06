/*
 * oled_ui.cpp —— astra OLED UI 的 SmartKB 适配 + 状态机核心。
 *
 * SmartKbHAL：astra HAL 的 SmartKB 实现（混合方案）——绘图转发 u8g2 内存 buffer，
 *   刷屏走现有 esp_lcd_panel(display_flush_full)，u8g2 R3 竖屏。
 *
 * 状态机：总览页 ⇄ 主菜单(astra 动画) → RGB / Pose / System 页。
 *   - 主菜单用 astra launcher 渲染（保留丝滑动画），Enter/Back 由本层拦截分发；
 *   - 总览页与三个配置页为自绘（oled_ui_pages.cpp），完全可控。
 */

#include "oled_ui.h"
#include "oled_ui_internal.h"

#include "astra/hal.h"
#include "astra/launcher.h"
#include "astra/menu.h"
#include "u8g2.h"
#include "display_device.h"

#include "esp_timer.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cmath>
#include <string>

/* u8g2 副本自带的 12px 字体（myfont.c 定义），作 astra 默认字体。 */
extern "C" const uint8_t u8g2_font_myfont[];

/* UI 状态机全局（供 oled_ui_pages.cpp 访问） */
UiMode         g_ui_mode = UI_OVERVIEW;
stSchedCtxTdf *g_ui_ctx  = nullptr;

namespace {

/* 键盘 Fn 动作投递的待处理按键（-1=无），下一帧 _keyScan 消费（仅主菜单模式）。 */
volatile int s_pending_key = -1;

class SmartKbHAL : public HAL {
public:
    SmartKbHAL()
    {
        config.screenWeight = 64;
        config.screenHeight = 128;
        config.screenBright = 255;
    }

    std::string type() override { return "SmartKB"; }

    void init() override
    {
        /* R3 竖屏 + dummy 回调（不让 u8g2 碰硬件，只用内存 buffer）。
           不调 u8g2_InitDisplay —— SSD1309 已由 display_init() 初始化。 */
        u8g2_Setup_ssd1306_128x64_noname_f(&m_u8g2, U8G2_R3,
                                           u8x8_byte_dummy, u8x8_gpio_dummy);
        u8g2_SetDrawColor(&m_u8g2, 1);
        u8g2_SetBitmapMode(&m_u8g2, 0);
        u8g2_SetFont(&m_u8g2, u8g2_font_myfont);
        u8g2_ClearBuffer(&m_u8g2);
    }

    void *_getCanvasBuffer() override { return u8g2_GetBufferPtr(&m_u8g2); }
    unsigned char _getBufferTileHeight() override { return u8g2_GetBufferTileHeight(&m_u8g2); }
    unsigned char _getBufferTileWidth() override { return u8g2_GetBufferTileWidth(&m_u8g2); }
    void _canvasClear() override { u8g2_ClearBuffer(&m_u8g2); }

    void _canvasUpdate() override
    {
        display_flush_full(static_cast<const uint8_t *>(u8g2_GetBufferPtr(&m_u8g2)));
    }

    void _setFont(const unsigned char *_font) override { u8g2_SetFont(&m_u8g2, _font); }
    unsigned char _getFontWidth(std::string &_text) override
    {
        return static_cast<unsigned char>(u8g2_GetUTF8Width(&m_u8g2, _text.c_str()));
    }
    unsigned char _getFontHeight() override
    {
        return static_cast<unsigned char>(u8g2_GetAscent(&m_u8g2) - u8g2_GetDescent(&m_u8g2));
    }
    void _setDrawType(unsigned char _type) override { u8g2_SetDrawColor(&m_u8g2, _type); }

    void _drawPixel(float _x, float _y) override { u8g2_DrawPixel(&m_u8g2, R(_x), R(_y)); }
    void _drawEnglish(float _x, float _y, const std::string &_t) override { u8g2_DrawStr(&m_u8g2, R(_x), R(_y), _t.c_str()); }
    void _drawChinese(float _x, float _y, const std::string &_t) override { u8g2_DrawUTF8(&m_u8g2, R(_x), R(_y), _t.c_str()); }
    void _drawVDottedLine(float _x, float _y, float _h) override { for (u8g2_uint_t i = 0; i < R(_h); i += 2) u8g2_DrawPixel(&m_u8g2, R(_x), R(_y) + i); }
    void _drawHDottedLine(float _x, float _y, float _l) override { for (u8g2_uint_t i = 0; i < R(_l); i += 2) u8g2_DrawPixel(&m_u8g2, R(_x) + i, R(_y)); }
    void _drawVLine(float _x, float _y, float _h) override { u8g2_DrawVLine(&m_u8g2, R(_x), R(_y), R(_h)); }
    void _drawHLine(float _x, float _y, float _l) override { u8g2_DrawHLine(&m_u8g2, R(_x), R(_y), R(_l)); }
    void _drawBMP(float _x, float _y, float _w, float _h, const unsigned char *_b) override { u8g2_DrawXBM(&m_u8g2, R(_x), R(_y), R(_w), R(_h), _b); }
    void _drawBox(float _x, float _y, float _w, float _h) override { u8g2_DrawBox(&m_u8g2, R(_x), R(_y), R(_w), R(_h)); }
    void _drawRBox(float _x, float _y, float _w, float _h, float _r) override { u8g2_DrawRBox(&m_u8g2, R(_x), R(_y), R(_w), R(_h), R(_r)); }
    void _drawCircle(float _x0, float _y0, float _r) override { u8g2_DrawCircle(&m_u8g2, R(_x0), R(_y0), R(_r), U8G2_DRAW_ALL); }
    void _drawDisc(float _x0, float _y0, float _r) override { u8g2_DrawDisc(&m_u8g2, R(_x0), R(_y0), R(_r), U8G2_DRAW_ALL); }
    void _drawFrame(float _x, float _y, float _w, float _h) override { u8g2_DrawFrame(&m_u8g2, R(_x), R(_y), R(_w), R(_h)); }
    void _drawRFrame(float _x, float _y, float _w, float _h, float _r) override { u8g2_DrawRFrame(&m_u8g2, R(_x), R(_y), R(_w), R(_h), R(_r)); }

    void _delay(unsigned long _mill) override { vTaskDelay(pdMS_TO_TICKS(_mill)); }
    unsigned long _millis() override { return static_cast<unsigned long>(esp_timer_get_time() / 1000); }
    unsigned long _getTick() override { return static_cast<unsigned long>(esp_timer_get_time()); }
    unsigned long _getRandomSeed() override { return esp_random(); }

    void _screenOn() override {}
    void _screenOff() override {}

    bool _getKey(key::KEY_INDEX) override { return false; }
    bool _getAnyKey() override { return false; }
    void _keyScan() override
    {
        int k = s_pending_key;
        if (k < 0 || k >= key::KEY_NUM) {
            return;
        }
        s_pending_key = -1;
        this->key[k] = key::CLICK;
        this->keyFlag = key::KEY_PRESSED;
    }

private:
    static u8g2_uint_t R(float v) { return static_cast<u8g2_uint_t>(lroundf(v)); }
    static uint8_t u8x8_byte_dummy(u8x8_t *, uint8_t, uint8_t, void *) { return 1; }
    static uint8_t u8x8_gpio_dummy(u8x8_t *, uint8_t, uint8_t, void *) { return 1; }

    u8g2_t m_u8g2;
};

SmartKbHAL       *s_hal      = nullptr;
astra::Launcher  *s_launcher = nullptr;
astra::Menu      *s_root     = nullptr;
int               s_menu_index = 0;   /* 主菜单选中项（0=RGB 1=Pose 2=System），与 astra 同步 */

}  // namespace

void ui_set_mode(UiMode m)
{
    g_ui_mode = m;
}

extern "C" void oled_ui_init(void *ctx)
{
    if (HAL::check()) {
        return;
    }
    g_ui_ctx = static_cast<stSchedCtxTdf *>(ctx);

    s_hal = new SmartKbHAL();
    HAL::inject(s_hal);                 /* inject 内部会调 hal->init() */
    display_set_mirror(true, true);     /* 配合 R3 校正竖屏朝向 */

    /* astra 主菜单：根列表 + 3 项 */
    s_root = new astra::List("SmartKB");
    s_root->addItem(new astra::List("RGB"));
    s_root->addItem(new astra::List("Pose"));
    s_root->addItem(new astra::List("System"));

    s_launcher = new astra::Launcher();
    s_launcher->init(s_root);

    g_ui_mode = UI_OVERVIEW;
}

extern "C" void oled_ui_tick(void)
{
    switch (g_ui_mode) {
    case UI_MENU:
        if (s_launcher != nullptr) {
            s_launcher->update();       /* astra 自己 keyScan(仅 UP/DOWN) + 渲染 + 刷屏 */
        }
        break;
    case UI_OVERVIEW: page_overview_render(); break;
    case UI_RGB:      page_rgb_render();      break;
    case UI_POSE:     page_pose_render();     break;
    case UI_SYS:      page_sys_render();      break;
    }
}

extern "C" void oled_ui_key(int k)
{
    switch (g_ui_mode) {
    case UI_OVERVIEW:
        if (k == OLED_UI_KEY_BACK) {     /* Fn+M：进入菜单 */
            ui_set_mode(UI_MENU);
        }
        break;
    case UI_MENU:
        if (k == OLED_UI_KEY_UP) {
            s_pending_key = k;           /* 喂 astra 做动画 */
            s_menu_index = (s_menu_index + 2) % 3;
        } else if (k == OLED_UI_KEY_DOWN) {
            s_pending_key = k;
            s_menu_index = (s_menu_index + 1) % 3;
        } else if (k == OLED_UI_KEY_ENTER) {
            ui_set_mode(s_menu_index == 0 ? UI_RGB :
                        s_menu_index == 1 ? UI_POSE : UI_SYS);
        } else if (k == OLED_UI_KEY_BACK) {
            ui_set_mode(UI_OVERVIEW);
        }
        break;
    case UI_RGB:  page_rgb_key(k);  break;
    case UI_POSE: page_pose_key(k); break;
    case UI_SYS:  page_sys_key(k);  break;
    }
}
