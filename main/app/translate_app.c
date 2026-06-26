/**
 * @file    translate_app.c
 * @brief   翻译模式状态机实现 — 按键捕获 + 缓冲区 + OLED + 提交
 * @author  hapever
 * @date    2026-06-25
 *
 * 状态流转：
 *   IDLE ──Fn+T──▶ CAPTURING ──Enter──▶ SUBMITTED ──ai完成──▶ IDLE
 *                      │  Esc                      │
 *                      └──────────▶ IDLE ◀─────────┘
 *
 * 按键 HID Usage 到 ASCII 的映射采用 US English 键盘布局。
 */

#include "translate_app.h"
#include "keymap.h"
#include "display_device.h"

static const char *TAG = "translate";

#define TM_BUF_SIZE  256

/* ── 状态机 ───────────────────────────────────────────────────── */

typedef enum {
    TM_IDLE = 0,
    TM_CAPTURING,
    TM_SUBMITTED,
} tm_state_t;

static tm_state_t s_state = TM_IDLE;
static char       s_buf[TM_BUF_SIZE];
static int        s_len = 0;
static stSchedCtxTdf *s_ctx = NULL;

/* ── OLED 辅助 ─────────────────────────────────────────────────── */

static void tm_show_status(const char *text)
{
    if (s_ctx == NULL || s_ctx->qhWifiDisplay == NULL) {
        return;
    }
    display_msg_t msg = {0};
    snprintf(msg.text, sizeof(msg.text), "%s", text);
    (void)xQueueSend(s_ctx->qhWifiDisplay, &msg, 0);
}

static void tm_show_buffer(void)
{
    if (s_ctx == NULL) {
        return;
    }

    /* line 1 via queue: last 8 chars of buffer */
    display_msg_t msg = {0};
    if (s_len == 0) {
        snprintf(msg.text, sizeof(msg.text), "Tran...");
    } else {
        int start = (s_len > 8) ? (s_len - 8) : 0;
        int show  = s_len - start;
        if (show > 8) show = 8;
        memcpy(msg.text, s_buf + start, (size_t)show);
        msg.text[show] = '\0';
    }
    (void)xQueueSend(s_ctx->qhWifiDisplay, &msg, 0);

    /* direct OLED lines 5-7 for multi-line preview (8-char portrait) */
    int tail_start = (s_len > 8) ? (s_len - 8) : 0;
    display_printf(5, "%.8s", s_len > 0 ? (s_buf + tail_start) : "Tran...");

    if (s_len > 8) {
        int mid_start = (s_len > 16) ? (s_len - 16) : 0;
        display_printf(6, "%.8s", s_buf + mid_start);
    } else {
        display_printf(6, " ");
    }

    if (s_len > 16) {
        int top_start = (s_len > 24) ? (s_len - 24) : 0;
        int top_show  = (s_len - top_start > 8) ? 8 : (s_len - top_start);
        char line[9];
        memcpy(line, s_buf + top_start, (size_t)top_show);
        line[top_show] = '\0';
        display_printf(7, "%.8s", line);
    } else {
        display_printf(7, " ");
    }
}

/* ── HID Usage → ASCII 反向映射（US English）────────────────────── */

static char hid_to_ascii(uint8_t keycode)
{
    /* 字母 A-Z: 0x04~0x1D */
    if (keycode >= 0x04 && keycode <= 0x1D) {
        return (char)('a' + (keycode - 0x04));
    }
    /* 数字 1-9: 0x1E~0x26; 0: 0x27 */
    if (keycode >= 0x1E && keycode <= 0x26) {
        return (char)('1' + (keycode - 0x1E));
    }
    if (keycode == 0x27) return '0';
    /* 标点 */
    switch (keycode) {
    case 0x2C: return ' ';     /* Space */
    case 0x2D: return '-';     /* - */
    case 0x2E: return '=';     /* = */
    case 0x2F: return '[';     /* [ */
    case 0x30: return ']';     /* ] */
    case 0x31: return '\\';    /* \ */
    case 0x33: return ';';     /* ; */
    case 0x34: return '\'';    /* ' */
    case 0x35: return '`';     /* ` */
    case 0x36: return ',';     /* , */
    case 0x37: return '.';     /* . */
    case 0x38: return '/';     /* / */
    default:   return '\0';    /* 不可映射 */
    }
}

/* ── 公共 API ──────────────────────────────────────────────────── */

bool translate_is_active(void)
{
    return s_state != TM_IDLE;
}

void translate_enter(stSchedCtxTdf *ctx)
{
    s_ctx   = ctx;
    s_state = TM_CAPTURING;
    s_len   = 0;
    memset(s_buf, 0, sizeof(s_buf));
    tm_show_buffer();
    ESP_LOGI(TAG, "translate mode entered");
}

void translate_exit(stSchedCtxTdf *ctx)
{
    s_state = TM_IDLE;
    s_len   = 0;
    memset(s_buf, 0, sizeof(s_buf));
    tm_show_status("Cancel");
    /* 恢复 OLED 空白区，让 display 任务接管 */
    display_printf(5, " ");
    display_printf(6, " ");
    display_printf(7, " ");
    ESP_LOGI(TAG, "translate mode exited (cancelled)");
    (void)ctx;
}

bool translate_handle_key(uint8_t row, uint8_t col, bool pressed,
                          stSchedCtxTdf *ctx)
{
    if (!pressed) {
        return true;  /* 松开事件也消费，不进 HID */
    }

    smartkb_key_t key = keymap_get(row, col);
    uint8_t kc        = key.keycode;

    /* 修饰键忽略（Ctrl/Shift/Alt/GUI/Fn） */
    if (kc == KC_NO && key.modifier != 0) {
        return true;
    }
    /* Fn 键自身忽略 */
    if (kc == KC_FN) {
        return true;
    }

    switch (kc) {
    case 0x29: /* Esc: 取消 */
        translate_exit(ctx);
        return true;

    case 0x28: /* Enter: 提交翻译 */
        if (s_state != TM_CAPTURING) {
            return true;
        }
        if (s_len == 0) {
            tm_show_status("BufEmpt");
            return true;
        }

        s_state = TM_SUBMITTED;
        tm_show_status("Wait...");

        /* 构造翻译请求并发送到 qhAiTranslate */
        ai_request_t req = {0};
        strncpy(req.text, s_buf, sizeof(req.text) - 1);
        req.caller = NULL;
        if (ctx->qhAiTranslate != NULL) {
            (void)xQueueSend(ctx->qhAiTranslate, &req, 0);
        }
        ESP_LOGI(TAG, "submit translate request: \"%.40s...\"", s_buf);
        return true;

    case 0x2A: /* Backspace: 删最后一个字符 */
        if (s_state != TM_CAPTURING) {
            return true;
        }
        if (s_len > 0) {
            s_len--;
            s_buf[s_len] = '\0';
            tm_show_buffer();
        }
        return true;

    default: {
        /* 普通键：映射回 ASCII，写入缓冲区 */
        if (s_state != TM_CAPTURING) {
            return true;
        }
        if (s_len >= (TM_BUF_SIZE - 1)) {
            ESP_LOGW(TAG, "buffer full, dropping char");
            return true;
        }
        char ch = hid_to_ascii(kc);
        if (ch == '\0') {
            /* 不可映射的键，忽略（如方向键、Home、F 区等） */
            return true;
        }
        s_buf[s_len++] = ch;
        s_buf[s_len]   = '\0';
        tm_show_buffer();
        return true;
    }
    }
}

void translate_on_result(stSchedCtxTdf *ctx, const char *result)
{
    s_state = TM_IDLE;
    s_len   = 0;
    memset(s_buf, 0, sizeof(s_buf));

    tm_show_status("AI ok");

    /* 恢复 OLED */
    display_printf(5, " ");
    display_printf(6, " ");
    display_printf(7, " ");

    ESP_LOGI(TAG, "translate result received: \"%.40s...\"",
             result ? result : "(null)");
    (void)ctx;
}
