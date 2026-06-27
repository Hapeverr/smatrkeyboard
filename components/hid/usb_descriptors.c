#include "usb_descriptors.h"

#include "class/hid/hid_device.h"
#include "tusb.h"

enum {
    ITF_NUM_CDC = 0,
    ITF_NUM_CDC_DATA,
    ITF_NUM_HID,
    ITF_NUM_TOTAL,
};

#define EPNUM_CDC_NOTIF  0x81
#define EPNUM_CDC_OUT    0x02
#define EPNUM_CDC_IN     0x82
#define EPNUM_HID_IN     0x83

#define CONFIG_TOTAL_LEN \
    (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_HID_DESC_LEN)

static const uint8_t desc_device[] = {
    18,
    TUSB_DESC_DEVICE,
    0x00, 0x02,
    TUSB_CLASS_MISC,
    MISC_SUBCLASS_COMMON,
    MISC_PROTOCOL_IAD,
    CFG_TUD_ENDPOINT0_SIZE,
    0x3A, 0x30,
    0x02, 0x40,
    0x00, 0x01,
    1,
    2,
    3,
    1,
};

static const uint8_t desc_hid_report[] = {
    TUD_HID_REPORT_DESC_KEYBOARD()
};

static const uint8_t desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN,
                          TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),

    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 0, EPNUM_CDC_NOTIF, 16,
                       EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),

    TUD_HID_DESCRIPTOR(ITF_NUM_HID, 0, HID_ITF_PROTOCOL_KEYBOARD,
                       sizeof(desc_hid_report), EPNUM_HID_IN,
                       CFG_TUD_HID_EP_BUFSIZE, 10),
};

#define USB_STR_HEADER(char_count) \
    ((uint16_t)((TUSB_DESC_STRING << 8) | (2U + (char_count) * 2U)))

static const uint16_t desc_str_langid[] = {
    USB_STR_HEADER(1),
    0x0409,
};

static const uint16_t desc_str_manufacturer[] = {
    USB_STR_HEADER(7),
    'S', 'm', 'a', 'r', 't', 'K', 'B',
};

static const uint16_t desc_str_product[] = {
    USB_STR_HEADER(16),
    'S', 'm', 'a', 'r', 't', 'K', 'B', ' ',
    'K', 'e', 'y', 'b', 'o', 'a', 'r', 'd',
};

static const uint16_t desc_str_serial[] = {
    USB_STR_HEADER(6),
    '0', '0', '0', '0', '0', '1',
};

uint8_t const *tud_descriptor_device_cb(void)
{
    return desc_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return desc_configuration;
}

uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance)
{
    (void)instance;
    return desc_hid_report;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;

    switch (index) {
    case 0:
        return desc_str_langid;
    case 1:
        return desc_str_manufacturer;
    case 2:
        return desc_str_product;
    case 3:
        return desc_str_serial;
    default:
        return NULL;
    }
}
