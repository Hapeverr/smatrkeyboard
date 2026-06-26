/**
 * @file    ai_client.c
 * @brief   AI 翻译 client device 层实现 — HTTP POST + JSON 解析
 * @author  hapever
 * @date    2026-06-25
 *
 * 不调 FreeRTOS API，只做 HTTP POST、JSON 解析、NVS 读取。
 * 调用方（ai_app）负责 WiFi 状态检查和错误码 → OLED / CDC 的映射。
 */

#include "ai_client.h"
#include "wifi_device.h"

#include "esp_http_client.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "cJSON.h"
#include "esp_rom_sys.h"
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

static const char *TAG = "ai_client";

#define HTTP_TIMEOUT_MS        10000
#define RATE_LIMIT_WAIT_MS      3000
#define NVS_PARTITION          "smartkb"
#define NVS_KEY_API_KEY        "api_key"
#define NVS_KEY_API_ENDPOINT   "api_endpoint"
#define DEFAULT_ENDPOINT       "https://api.deepseek.com/v1/chat/completions"
#define MAX_RESPONSE_LEN        8192
#define MAX_API_KEY_LEN         128

/* ========================================================================
 * NVS 读取辅助
 * ======================================================================== */

static bool nvs_read_str(const char *key, char *buf, size_t buf_len)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_PARTITION, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_open(%s) failed: %s", NVS_PARTITION, esp_err_to_name(err));
        return false;
    }
    size_t required = buf_len;
    err = nvs_get_str(handle, key, buf, &required);
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_get_str(%s) failed: %s", key, esp_err_to_name(err));
        return false;
    }
    return true;
}

/* ========================================================================
 * HTTP 响应收集与 JSON 解析
 * ======================================================================== */

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    if (evt->event_id != HTTP_EVENT_ON_DATA) {
        return ESP_OK;
    }
    char **body_ptr = (char **)evt->user_data;
    if (*body_ptr == NULL) {
        *body_ptr = (char *)malloc(MAX_RESPONSE_LEN);
        if (*body_ptr == NULL) {
            return ESP_FAIL;
        }
        (*body_ptr)[0] = '\0';
    }
    size_t cur = strlen(*body_ptr);
    size_t room = MAX_RESPONSE_LEN - cur - 1;
    size_t n = (evt->data_len < room) ? evt->data_len : room;
    memcpy(*body_ptr + cur, evt->data, n);
    (*body_ptr)[cur + n] = '\0';
    return ESP_OK;
}

static bool parse_response_json(const char *json_str, char *result, int result_max)
{
    if (json_str == NULL || result == NULL || result_max <= 0) {
        return false;
    }
    cJSON *root = cJSON_Parse(json_str);
    if (root == NULL) {
        ESP_LOGE(TAG, "JSON parse failed");
        return false;
    }
    bool ok = false;
    cJSON *choices = cJSON_GetObjectItem(root, "choices");
    if (choices != NULL && cJSON_IsArray(choices)) {
        cJSON *first = cJSON_GetArrayItem(choices, 0);
        if (first != NULL) {
            cJSON *message = cJSON_GetObjectItem(first, "message");
            if (message != NULL) {
                cJSON *content = cJSON_GetObjectItem(message, "content");
                if (content != NULL && cJSON_IsString(content) &&
                    content->valuestring != NULL) {
                    strncpy(result, content->valuestring, result_max - 1);
                    result[result_max - 1] = '\0';
                    ok = true;
                }
            }
        }
    }
    if (!ok) {
        ESP_LOGE(TAG, "response missing choices[0].message.content");
    }
    cJSON_Delete(root);
    return ok;
}

/* ========================================================================
 * 请求 JSON 构造
 * ======================================================================== */

static int build_request_json(char *buf, size_t buf_len,
                               const char *text, const char *from_lang,
                               const char *to_lang)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "model", "deepseek-chat");

    cJSON *messages = cJSON_AddArrayToObject(root, "messages");

    char system_prompt[256];
    snprintf(system_prompt, sizeof(system_prompt),
             "You are a translator. Translate from %s to %s. "
             "Only output the translated text, no explanations.",
             from_lang, to_lang);

    cJSON *sys_msg = cJSON_CreateObject();
    cJSON_AddStringToObject(sys_msg, "role", "system");
    cJSON_AddStringToObject(sys_msg, "content", system_prompt);
    cJSON_AddItemToArray(messages, sys_msg);

    cJSON *user_msg = cJSON_CreateObject();
    cJSON_AddStringToObject(user_msg, "role", "user");
    cJSON_AddStringToObject(user_msg, "content", text);
    cJSON_AddItemToArray(messages, user_msg);

    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (json_str == NULL) {
        return -1;
    }
    size_t len = strlen(json_str);
    if (len >= buf_len) {
        free(json_str);
        return -1;
    }
    strncpy(buf, json_str, buf_len - 1);
    buf[buf_len - 1] = '\0';
    free(json_str);
    return (int)len;
}

/* ========================================================================
 * 单次 HTTP 请求
 * ======================================================================== */

static int do_translate_request(const char *api_key, const char *endpoint,
                                 const char *post_data,
                                 char *result, int result_max)
{
    char *response_body = NULL;
    esp_http_client_config_t config = {
        .url = endpoint,
        .method = HTTP_METHOD_POST,
        .timeout_ms = HTTP_TIMEOUT_MS,
        .event_handler = http_event_handler,
        .user_data = &response_body,
        .buffer_size = 1024,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return AI_ERR_REQUEST_FAILED;
    }

    char auth_header[256];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", api_key);
    auth_header[sizeof(auth_header) - 1] = '\0';
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, post_data, (int)strlen(post_data));

    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    int ret = 0;
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP request failed: %s", esp_err_to_name(err));
        ret = AI_ERR_REQUEST_FAILED;
        goto cleanup;
    }

    switch (status) {
    case 200:
        if (response_body == NULL || response_body[0] == '\0') {
            ret = AI_ERR_PARSE;
        } else if (!parse_response_json(response_body, result, result_max)) {
            ret = AI_ERR_PARSE;
        }
        break;
    case 401:
        ESP_LOGE(TAG, "HTTP 401 — invalid API key");
        ret = AI_ERR_UNAUTHORIZED;
        break;
    case 429:
        ESP_LOGW(TAG, "HTTP 429 — rate limited");
        ret = AI_ERR_RATE_LIMITED;
        break;
    case 500:
        ESP_LOGE(TAG, "HTTP 500 — server error");
        ret = AI_ERR_SERVER;
        break;
    default:
        ESP_LOGE(TAG, "HTTP %d", status);
        ret = (status >= 500) ? AI_ERR_SERVER : AI_ERR_REQUEST_FAILED;
        break;
    }

cleanup:
    if (response_body != NULL) {
        free(response_body);
    }
    return ret;
}

/* ========================================================================
 * 公开 API
 * ======================================================================== */

int ai_translate(const char *text, const char *from_lang, const char *to_lang,
                 char *result, int result_max_len)
{
    if (text == NULL || from_lang == NULL || to_lang == NULL ||
        result == NULL || result_max_len <= 0) {
        return AI_ERR_REQUEST_FAILED;
    }

    /* 检查 WiFi */
    if (wifi_get_state().status != WIFI_DEVICE_ONLINE) {
        ESP_LOGW(TAG, "WiFi not online");
        return AI_ERR_WIFI_OFFLINE;
    }

    /* 读 NVS */
    char api_key[MAX_API_KEY_LEN];
    if (!nvs_read_str(NVS_KEY_API_KEY, api_key, sizeof(api_key))) {
        return AI_ERR_NVS_NOT_CONFIG;
    }

    char endpoint[256];
    if (!nvs_read_str(NVS_KEY_API_ENDPOINT, endpoint, sizeof(endpoint))) {
        strncpy(endpoint, DEFAULT_ENDPOINT, sizeof(endpoint) - 1);
        endpoint[sizeof(endpoint) - 1] = '\0';
    }

    /* 构造 body */
    char post_data[4096];
    if (build_request_json(post_data, sizeof(post_data), text, from_lang, to_lang) < 0) {
        return AI_ERR_REQUEST_FAILED;
    }

    ESP_LOGI(TAG, "translate %s→%s: \"%.30s...\"", from_lang, to_lang, text);

    /* 首次请求 */
    int ret = do_translate_request(api_key, endpoint, post_data,
                                    result, result_max_len);
    if (ret == 0) {
        return 0;
    }

    /* 按错误类型决定是否重试 */
    switch (ret) {
    case AI_ERR_WIFI_OFFLINE:
    case AI_ERR_UNAUTHORIZED:
    case AI_ERR_NVS_NOT_CONFIG:
    case AI_ERR_PARSE:
    case AI_ERR_REQUEST_FAILED:
        return ret; /* 不重试 */

    case AI_ERR_NETWORK:
    case AI_ERR_SERVER:
        ESP_LOGW(TAG, "retry after err=%d", ret);
        break;

    case AI_ERR_RATE_LIMITED:
        ESP_LOGW(TAG, "rate limited, wait %d ms", RATE_LIMIT_WAIT_MS);
        for (int i = 0; i < RATE_LIMIT_WAIT_MS; i++) {
            esp_rom_delay_us(1000);
        }
        break;

    default:
        return ret;
    }

    /* 重试 */
    ESP_LOGI(TAG, "retrying...");
    return do_translate_request(api_key, endpoint, post_data,
                                 result, result_max_len);
}

/* ========================================================================
 * 语言检测
 * ======================================================================== */

const char *detect_language(const char *text)
{
    if (text == NULL || text[0] == '\0') {
        return "auto";
    }

    int total = 0;
    int chinese = 0;
    const uint8_t *p = (const uint8_t *)text;

    while (*p != '\0') {
        if (*p <= 0x7F) {
            total++;
            p++;
        } else if (*p >= 0xE4 && *p <= 0xE9) {
            /* 中文 UTF-8 首字节范围（CJK Unified Ideographs） */
            chinese++;
            total++;
            p += 3;
        } else {
            total++;
            uint8_t c = *p;
            int skip = ((c & 0xE0) == 0xC0) ? 2 :
                       ((c & 0xF0) == 0xE0) ? 3 : 4;
            p += skip;
        }
    }

    if (total == 0) {
        return "auto";
    }

    float ratio = (float)chinese / (float)total;
    if (ratio >= 0.4f) return "zh";
    if (ratio <= 0.1f) return "en";
    return "auto";
}
