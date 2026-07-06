/*
 * oled_ui_pages.cpp —— 自绘页面：总览页 + RGB / Pose / System 配置页。
 *
 * 用 astra HAL 静态绘图接口作画（底层走 u8g2 + esp_lcd_panel）。
 * 数据源与动作全部复用现有 C API：wifi / stats / translate / pose_app / fn_actions。
 * 参数改动即时生效并落 NVS（RGB 走 fn_actions，Pose 走 pose_app）。
 */

#include "oled_ui.h"
#include "oled_ui_internal.h"

#include "astra/hal.h"
#include "wifi_device.h"
#include "stats_device.h"
#include "translate_app.h"
#include "pose_app.h"
#include "fn_actions.h"

#include "esp_timer.h"
#include "esp_netif_sntp.h"
#include "esp_netif.h"

#include <cstdio>
#include <cstdlib>   /* setenv */
#include <ctime>

namespace {

const char *COLOR_NAMES[8]  = {"Red", "White", "Purple", "Yellow", "Green", "Cyan", "Blue", "Pink"};
const char *EFFECT_NAMES[4] = {"Solid", "Blink", "Breath", "Off"};

int s_rgb_sel  = 0;   /* 0=颜色 1=亮度 2=效果 */
int s_pose_sel = 0;   /* 0=开关 1=阈值 */

bool s_sntp_started = false;

/* WiFi 在线后启动一次 SNTP 授时（时区东八区）。 */
void ensure_sntp(void)
{
    if (s_sntp_started) {
        return;
    }
    wifi_device_state_t w = wifi_get_state();
    if (w.status != WIFI_DEVICE_ONLINE) {
        return;
    }
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    if (esp_netif_sntp_init(&cfg) == ESP_OK) {
        setenv("TZ", "CST-8", 1);
        tzset();
        s_sntp_started = true;
    }
}

/* 画一行「> 标签」选中标记 + 文本，y 为基线。 */
void draw_item(int y, bool selected, const char *text)
{
    if (selected) {
        HAL::drawEnglish(0, y, ">");
    }
    HAL::drawEnglish(10, y, text);
}

}  // namespace

/* ============================ 总览页 ============================ */

void page_overview_render(void)
{
    char buf[24];

    HAL::canvasClear();
    HAL::setDrawType(1);

    HAL::drawEnglish(4, 14, "SmartKB");
    HAL::drawHLine(0, 18, 64);

    /* 时间（NTP） */
    ensure_sntp();
    time_t now = 0;
    time(&now);
    if (now > 1600000000) {           /* 已授时 */
        struct tm tmv;
        localtime_r(&now, &tmv);
        strftime(buf, sizeof(buf), "%H:%M", &tmv);
    } else {
        snprintf(buf, sizeof(buf), "--:--");
    }
    HAL::drawEnglish(4, 42, buf);

    /* WiFi */
    wifi_device_state_t w = wifi_get_state();
    HAL::drawEnglish(4, 64, wifi_get_status_text(w.status));

    /* WPM */
    stats_snapshot_t s;
    stats_get_snapshot(&s);
    snprintf(buf, sizeof(buf), "WPM:%u", (unsigned)(s.wpm > 999 ? 999 : s.wpm));
    HAL::drawEnglish(4, 86, buf);

    /* AI 忙/闲（复用 translate_is_active） */
    snprintf(buf, sizeof(buf), "AI:%s", translate_is_active() ? "busy" : "idle");
    HAL::drawEnglish(4, 108, buf);

    HAL::drawEnglish(2, 126, "Fn+M menu");
    HAL::canvasUpdate();
}

/* ============================ RGB 页 ============================ */

void page_rgb_render(void)
{
    char l0[24], l1[24], l2[24];

    HAL::canvasClear();
    HAL::setDrawType(1);
    HAL::drawEnglish(4, 14, "RGB");
    HAL::drawHLine(0, 18, 64);

    snprintf(l0, sizeof(l0), "Clr:%s", COLOR_NAMES[fn_actions_rgb_get_color_idx() % 8]);
    snprintf(l1, sizeof(l1), "Brt:%u0%%", (unsigned)(fn_actions_rgb_get_bright_idx() % 10 + 1));
    snprintf(l2, sizeof(l2), "Eff:%s", EFFECT_NAMES[fn_actions_rgb_get_effect_idx() % 4]);

    draw_item(42, s_rgb_sel == 0, l0);
    draw_item(66, s_rgb_sel == 1, l1);
    draw_item(90, s_rgb_sel == 2, l2);

    HAL::drawEnglish(2, 126, "Ent:chg M:bk");
    HAL::canvasUpdate();
}

void page_rgb_key(int key)
{
    if (key == OLED_UI_KEY_BACK) {
        ui_set_mode(UI_MENU);
    } else if (key == OLED_UI_KEY_UP) {
        s_rgb_sel = (s_rgb_sel + 2) % 3;
    } else if (key == OLED_UI_KEY_DOWN) {
        s_rgb_sel = (s_rgb_sel + 1) % 3;
    } else if (key == OLED_UI_KEY_ENTER) {
        switch (s_rgb_sel) {
        case 0: fn_actions_rgb_cycle_color(g_ui_ctx);  break;
        case 1: fn_actions_rgb_bright_cycle(g_ui_ctx); break;
        case 2: fn_actions_rgb_cycle_effect(g_ui_ctx); break;
        }
    }
}

/* ============================ Pose 页 ============================ */

void page_pose_render(void)
{
    char l0[24], l1[24];

    HAL::canvasClear();
    HAL::setDrawType(1);
    HAL::drawEnglish(4, 14, "Pose");
    HAL::drawHLine(0, 18, 64);

    snprintf(l0, sizeof(l0), "Sw:%s", pose_app_is_warning_enabled() ? "ON" : "OFF");
    snprintf(l1, sizeof(l1), "Deg:%.0f", (double)pose_app_get_warning_deg());

    draw_item(48, s_pose_sel == 0, l0);
    draw_item(76, s_pose_sel == 1, l1);

    HAL::drawEnglish(2, 126, "Ent:chg M:bk");
    HAL::canvasUpdate();
}

void page_pose_key(int key)
{
    if (key == OLED_UI_KEY_BACK) {
        ui_set_mode(UI_MENU);
    } else if (key == OLED_UI_KEY_UP || key == OLED_UI_KEY_DOWN) {
        s_pose_sel = (s_pose_sel + 1) % 2;
    } else if (key == OLED_UI_KEY_ENTER) {
        if (s_pose_sel == 0) {
            pose_app_set_warning_enabled(!pose_app_is_warning_enabled());
        } else {
            float d = pose_app_get_warning_deg() + 5.0f;   /* 循环 10..45 步进 5° */
            if (d > 45.0f) {
                d = 10.0f;
            }
            pose_app_set_warning_deg(d);
        }
    }
}

/* ============================ System 页（只读） ============================ */

void page_sys_render(void)
{
    char buf[24];

    HAL::canvasClear();
    HAL::setDrawType(1);
    HAL::drawEnglish(4, 14, "System");
    HAL::drawHLine(0, 18, 64);

    HAL::drawEnglish(4, 40, "Ver:1.0");

    wifi_device_state_t w = wifi_get_state();
    if (w.status == WIFI_DEVICE_ONLINE) {
        snprintf(buf, sizeof(buf), IPSTR, IP2STR(&w.ip));
    } else {
        snprintf(buf, sizeof(buf), "IP:--");
    }
    HAL::drawEnglish(4, 62, buf);

    uint32_t sec = (uint32_t)(esp_timer_get_time() / 1000000);
    snprintf(buf, sizeof(buf), "Up:%lum", (unsigned long)(sec / 60));
    HAL::drawEnglish(4, 84, buf);

    HAL::drawEnglish(2, 126, "M:back");
    HAL::canvasUpdate();
}

void page_sys_key(int key)
{
    if (key == OLED_UI_KEY_BACK) {
        ui_set_mode(UI_MENU);
    }
}
