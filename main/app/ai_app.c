/**
 * @file    ai_app.c
 * @brief   AI 翻译 app 层实现 — FreeRTOS 任务
 * @author  hapever
 * @date    2026-06-25
 *
 * 数据流：
 *   qhAiTranslate (ai_request_t)
 *     → ai_translate()
 *       → 成功：cdc_write_string 发译文
 *       → 失败：cdc_write_string 发错误码
 */

#include "ai_app.h"
#include "ai_client.h"
#include "cdc_device.h"
#include "translate_app.h"
#include "keymap.h"

static const char *TAG = "ai";

/* ========================================================================
 * 错误码 → 可读文本映射
 * ======================================================================== */

static const char *ai_err_to_text(int err_code)
{
    /* 所有状态字符串 ≤8 字符，适配 OLED 竖屏 8 字/行限制 */
    switch (err_code) {
    case AI_ERR_WIFI_OFFLINE:   return "WiFi:FL";   /* per wifi-conventions     */
    case AI_ERR_NETWORK:        return "net:err";
    case AI_ERR_UNAUTHORIZED:   return "key:err";
    case AI_ERR_RATE_LIMITED:   return "rate:lim";
    case AI_ERR_SERVER:         return "srv:err";
    case AI_ERR_NVS_NOT_CONFIG: return "nvs:err";
    case AI_ERR_PARSE:          return "prs:err";
    case AI_ERR_REQUEST_FAILED: return "req:err";
    default:                    return "unk:err";
    }
}

/* ========================================================================
 * CDC 输出辅助
 *
 * 格式（与 CDC 协议一致）：
 *   成功：AI:<translated_text>\n
 *   失败：AI:err:<error_text>\n
 * ======================================================================== */

static void cdc_send_ai_ok(const char *result)
{
    if (result == NULL) {
        return;
    }

    /* 先发前缀，再发正文，最后换行。
     * cdc_write_string 内部会调 tud_cdc_write + flush，
     * 多次调用会产生多条 USB 包，但 PC 端以 \n 为界拆分，不影响解析。
     */
    cdc_write_string("AI:");
    cdc_write_string(result);
    cdc_write_string("\n");
}

static void cdc_send_ai_err(int err_code)
{
    const char *err_text = ai_err_to_text(err_code);
    cdc_write_string("AI:err:");
    cdc_write_string(err_text);
    cdc_write_string("\n");
}

/* ========================================================================
 * HID 模拟打字 —— 将翻译结果逐字符转换为 HID 按键序列
 *
 * 仅支持 ASCII 可打印字符（a-z、A-Z、0-9、基本标点）。
 * US English 键盘布局，非 ASCII 字符（中文等）静默跳过。
 * 每次按键：key-down → delay → key-up → delay
 * ======================================================================== */

#define HID_TYPE_DELAY_MS  15   /* 每个按键动作之间的延迟（毫秒） */

/**
 * @brief ASCII 字符 → HID 修饰键 + 键码（US English 布局）
 * @return true 映射成功，false 该字符无法通过 HID 键盘表达
 */
static bool ascii_to_hid(char c, uint8_t *modifier, uint8_t *keycode)
{
    *modifier = 0;

    /* 小写字母 a-z */
    if (c >= 'a' && c <= 'z') {
        *keycode = (uint8_t)(0x04 + (c - 'a'));
        return true;
    }
    /* 大写字母 A-Z：加 Shift */
    if (c >= 'A' && c <= 'Z') {
        *keycode  = (uint8_t)(0x04 + (c - 'A'));
        *modifier = 0x02; /* Left Shift */
        return true;
    }
    /* 数字 1-9 */
    if (c >= '1' && c <= '9') {
        *keycode = (uint8_t)(0x1E + (c - '1'));
        return true;
    }
    /* 数字 0 */
    if (c == '0') { *keycode = 0x27; return true; }
    /* 空格 */
    if (c == ' ') { *keycode = 0x2C; return true; }
    /* 换行 → Enter */
    if (c == '\n') { *keycode = 0x28; return true; }
    /* 标点（无 Shift 版本） */
    if (c == '.')  { *keycode = 0x37; return true; }
    if (c == ',')  { *keycode = 0x36; return true; }
    if (c == '-')  { *keycode = 0x2D; return true; }
    if (c == '/')  { *keycode = 0x38; return true; }
    if (c == ';')  { *keycode = 0x33; return true; }
    if (c == '\'') { *keycode = 0x34; return true; }
    /* 标点（需要 Shift） */
    if (c == '?')  { *keycode = 0x38; *modifier = 0x02; return true; }
    if (c == '!')  { *keycode = 0x1E; *modifier = 0x02; return true; }
    if (c == ':')  { *keycode = 0x33; *modifier = 0x02; return true; }
    if (c == '"')  { *keycode = 0x34; *modifier = 0x02; return true; }

    return false; /* 不可映射（中文等非 ASCII 字符） */
}

/**
 * @brief 通过 HID 键盘逐字打出字符串
 *
 * 每个字符执行 key-down → delay → key-up → delay 序列。
 * 在 ai_app task 上下文中调用，会短暂阻塞（每字符 ~30ms）。
 *
 * @param text  待打出的 null-terminated 字符串
 */
static void hid_type_string(const char *text)
{
    if (text == NULL || text[0] == '\0') {
        return;
    }

    size_t len = strlen(text);
    uint8_t zero_keycode[6] = {0};

    for (size_t i = 0; i < len; i++) {
        uint8_t modifier = 0;
        uint8_t keycode  = 0;

        if (!ascii_to_hid(text[i], &modifier, &keycode)) {
            continue;  /* 跳过无法映射的字符 */
        }

        /* key-down */
        uint8_t kc_arr[6] = {keycode, 0, 0, 0, 0, 0};
        hid_keyboard_report(modifier, kc_arr);
        vTaskDelay(pdMS_TO_TICKS(HID_TYPE_DELAY_MS));

        /* key-up（松开所有键） */
        hid_keyboard_report(0, zero_keycode);
        vTaskDelay(pdMS_TO_TICKS(HID_TYPE_DELAY_MS));
    }
}

/**
 * @brief 发送显示消息到 OLED（通过 qhWifiDisplay 队列）
 */
static void ai_publish_display(stSchedCtxTdf *ctx, const char *text)
{
    if (ctx == NULL || ctx->qhWifiDisplay == NULL || text == NULL) {
        return;
    }
    display_msg_t msg = {0};
    snprintf(msg.text, sizeof(msg.text), "%s", text);
    (void)xQueueSend(ctx->qhWifiDisplay, &msg, 0);
}

/* ========================================================================
 * 翻译请求处理
 * ======================================================================== */

static void handle_translate_request(stSchedCtxTdf *ctx,
                                      const ai_request_t *req)
{
    if (req == NULL || req->text[0] == '\0') {
        ESP_LOGW(TAG, "empty translate request");
        cdc_write_string("AI:err:empty_text\n");
        translate_on_result(ctx, NULL);
        return;
    }

    /* 自动检测源语言 */
    const char *from_lang = detect_language(req->text);

    /* 选择翻译方向：中文 ↔ 英文 */
    const char *to_lang;
    if (from_lang[0] == 'z' && from_lang[1] == 'h') {
        /* 源语言是中文 → 翻译为英文 */
        to_lang = "en";
    } else {
        /* 源语言是英文或混合 → 翻译为中文 */
        to_lang = "zh";
    }

    ESP_LOGI(TAG, "translate request: \"%.40s...\" %s→%s",
             req->text, from_lang, to_lang);

    /* 调用 ai_client 发起 HTTP 请求 */
    char result[2048];
    result[0] = '\0';
    int ret = ai_translate(req->text, from_lang, to_lang,
                            result, sizeof(result));

    if (ret == 0) {
        ESP_LOGI(TAG, "translate ok: \"%.40s...\"", result);
        cdc_send_ai_ok(result);

        /* HID 模拟打字输出翻译结果 */
        hid_type_string(result);

        /* OLED 显示结果 */
        ai_publish_display(ctx, "AI ok");
    } else {
        ESP_LOGW(TAG, "translate failed: err=%d (%s)",
                 ret, ai_err_to_text(ret));
        cdc_send_ai_err(ret);

        /* OLED 显示错误 */
        ai_publish_display(ctx, ai_err_to_text(ret));
    }

    /* 退出翻译模式（如果在翻译模式下） */
    translate_on_result(ctx, result);

    (void)req->caller; /* caller 预留，当前通过 CDC 回调通知 */
}

/* ========================================================================
 * 任务入口
 * ======================================================================== */

void task_ai(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    ESP_LOGI(TAG, "task running");

    ai_request_t req;

    while (1) {
        if (ctx->qhAiTranslate == NULL) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        /* 阻塞等待翻译请求 */
        if (xQueueReceive(ctx->qhAiTranslate, &req, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        handle_translate_request(ctx, &req);
    }
}
