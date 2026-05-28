#include "hid.h"
#include "esp_log.h"

static const char *TAG = "hid";

void hid_init(void)
{
    /*
     * When TinyUSB is ready, uncomment:
     *   #include "tusb.h"
     *   tusb_init();
     *
     * Also enable CONFIG_TINYUSB_ENABLED via idf.py menuconfig:
     *   Component config → USB-OTG → TinyUSB Stack
     */
    ESP_LOGI(TAG, "initialized (TinyUSB stub — enumeration out of scope)");
}

void task_hid(void *pvParameters)
{
    ESP_LOGI(TAG, "task running");
    while (1) {
        /* TODO: dequeue keyboard_event_t, build HID report, transmit */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
