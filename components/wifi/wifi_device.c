#include "wifi_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include <string.h>

static const char *TAG = "wifi";

/**
 * @brief 从 NVS 读取字符串，若不存在则返回 fallback
 * @param key   NVS key
 * @param buf   输出缓冲区
 * @param size  缓冲区大小
 * @param fall  代码默认值（config.h 里的 #define）
 */
static void nvs_get_str_or_default(const char *key, char *buf,
                                   size_t size, const char *fall)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open("smartkb", NVS_READONLY, &handle);
    if (err != ESP_OK) {
        strncpy(buf, fall, size - 1);
        return;
    }

    size_t len = size;
    err = nvs_get_str(handle, key, buf, &len);
    nvs_close(handle);

    if (err != ESP_OK) {
        strncpy(buf, fall, size - 1);
    }
}

static wifi_device_state_t s_state = {
    .status = WIFI_DEVICE_IDLE,
    .got_ip = false,
    .retry_count = 0,
    .ip.addr = 0,
};

static void wifi_set_status(wifi_device_status_t status)
{
    s_state.status = status;
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    esp_err_t err;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        s_state.retry_count = 0;
        s_state.got_ip = false;
        s_state.ip.addr = 0;
        wifi_set_status(WIFI_DEVICE_CONNECTING);
        ESP_LOGI(TAG, "connecting to AP");
        err = esp_wifi_connect();
        if (err != ESP_OK) {
            wifi_set_status(WIFI_DEVICE_FAILED);
            ESP_LOGE(TAG, "connect start failed: %s", esp_err_to_name(err));
        }
        return;
    }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disc =
            (const wifi_event_sta_disconnected_t *)event_data;
        s_state.got_ip = false;
        s_state.ip.addr = 0;

        if (s_state.retry_count < WIFI_MAX_RETRY) {
            s_state.retry_count++;
            wifi_set_status(WIFI_DEVICE_RETRYING);
            ESP_LOGW(TAG, "disconnected reason=%u, retry %u/%u",
                     (unsigned int)disc->reason,
                     (unsigned int)s_state.retry_count,
                     (unsigned int)WIFI_MAX_RETRY);
            err = esp_wifi_connect();
            if (err != ESP_OK) {
                wifi_set_status(WIFI_DEVICE_FAILED);
                ESP_LOGE(TAG, "reconnect failed: %s", esp_err_to_name(err));
            }
        } else {
            wifi_set_status(WIFI_DEVICE_FAILED);
            ESP_LOGE(TAG, "connect failed after %u retries",
                     (unsigned int)WIFI_MAX_RETRY);
        }
        return;
    }

    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = (const ip_event_got_ip_t *)event_data;
        s_state.retry_count = 0;
        s_state.got_ip = true;
        s_state.ip = event->ip_info.ip;
        wifi_set_status(WIFI_DEVICE_ONLINE);
        ESP_LOGI(TAG, "got ip: " IPSTR, IP2STR(&s_state.ip));
    }
}

void wifi_init(void)
{
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        wifi_event_handler,
                                                        NULL,
                                                        NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        wifi_event_handler,
                                                        NULL,
                                                        NULL));

    wifi_config_t wifi_config = {0};

    /* 优先 NVS 配置，没配过则回退 config.h 默认值 */
    char ssid[33] = {0};
    char password[65] = {0};
    nvs_get_str_or_default("wifi_ssid", ssid, sizeof(ssid), WIFI_SSID);
    nvs_get_str_or_default("wifi_password", password, sizeof(password), WIFI_PASSWORD);

    strncpy((char *)wifi_config.sta.ssid, ssid,
            sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, password,
            sizeof(wifi_config.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "initialized (STA, ssid: \"%s\")", ssid);
}

wifi_device_state_t wifi_get_state(void)
{
    return s_state;
}

const char *wifi_get_status_text(wifi_device_status_t status)
{
    switch (status) {
    case WIFI_DEVICE_IDLE:
        return "WiFi:--";
    case WIFI_DEVICE_CONNECTING:
        return "WiFi:..";
    case WIFI_DEVICE_RETRYING:
        return "WiFi:Re";
    case WIFI_DEVICE_ONLINE:
        return "WiFi:OK";
    case WIFI_DEVICE_FAILED:
        return "WiFi:FL";
    default:
        return "WiFi:??";
    }
}
