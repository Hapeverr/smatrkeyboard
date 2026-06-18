#include "stats_device.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "stats";
static const char *NVS_KEY_TOTAL = "total";

static stats_snapshot_t s_snapshot;
static uint32_t s_first_key_ms;

static uint16_t compute_wpm(uint32_t session_presses, uint32_t elapsed_ms)
{
    if (session_presses == 0 || elapsed_ms < 1000U) {
        return 0;
    }

    return (uint16_t)((session_presses * 60000U) / (elapsed_ms * 5U));
}

void stats_init(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_PARTITION_NAME, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        uint32_t total = 0;
        err = nvs_get_u32(nvs_handle, NVS_KEY_TOTAL, &total);
        if (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) {
            memset(&s_snapshot, 0, sizeof(s_snapshot));
            s_snapshot.total_presses = total;
        } else {
            ESP_LOGW(TAG, "read total failed: %s", esp_err_to_name(err));
        }
        nvs_close(nvs_handle);
    } else {
        ESP_LOGW(TAG, "open NVS failed: %s", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "initialized (NVS partition: \"%s\")", NVS_PARTITION_NAME);
}

void stats_record_key_press(const char *key_name, uint32_t now_ms)
{
    if (key_name == NULL) {
        key_name = "?";
    }

    if (s_first_key_ms == 0) {
        s_first_key_ms = now_ms == 0 ? 1U : now_ms;
    }

    snprintf(s_snapshot.last_key, sizeof(s_snapshot.last_key), "%s", key_name);
    s_snapshot.session_presses++;
    s_snapshot.total_presses++;
    s_snapshot.has_key = true;
    s_snapshot.wpm = compute_wpm(s_snapshot.session_presses,
                                 now_ms - s_first_key_ms + 1U);
}

void stats_get_snapshot(stats_snapshot_t *snapshot)
{
    if (snapshot == NULL) {
        return;
    }

    *snapshot = s_snapshot;
}

esp_err_t stats_persist(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_PARTITION_NAME, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_set_u32(nvs_handle, NVS_KEY_TOTAL, s_snapshot.total_presses);
    if (err == ESP_OK) {
        err = nvs_commit(nvs_handle);
    }
    nvs_close(nvs_handle);

    return err;
}
