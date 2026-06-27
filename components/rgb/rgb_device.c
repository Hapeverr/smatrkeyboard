#include "rgb_device.h"

#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "rgb";

static led_strip_handle_t s_led_strip;
static uint8_t s_brightness = RGB_DEFAULT_BRIGHTNESS;

static uint8_t scale_channel(uint8_t channel)
{
    return (uint8_t)(((uint16_t)channel * s_brightness) / RGB_BRIGHTNESS_MAX);
}

void rgb_init(void)
{
    led_strip_config_t strip_config = {
        .strip_gpio_num = RGB_GPIO,
        .max_leds = RGB_LED_COUNT,
    };

    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = RGB_RMT_RESOLUTION_HZ,
        .flags.with_dma = false,
    };

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config,
                                             &s_led_strip));
    ESP_ERROR_CHECK(rgb_off());

#if SMARTKB_RGB_BOOT_TEST
    ESP_ERROR_CHECK(rgb_set_brightness(RGB_DEFAULT_BRIGHTNESS));
    ESP_ERROR_CHECK(rgb_set_rgb(255, 0, 0));
    ESP_LOGW(TAG, "temporary RGB boot test enabled: solid red on GPIO %d", RGB_GPIO);
#endif

    ESP_LOGI(TAG, "initialized WS2812B on GPIO %d", RGB_GPIO);
}

esp_err_t rgb_set_brightness(uint8_t brightness)
{
    s_brightness = brightness;
    return ESP_OK;
}

uint8_t rgb_get_brightness(void)
{
    return s_brightness;
}

esp_err_t rgb_set_color(rgb_color_t color)
{
    if (s_led_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    for (uint16_t i = 0; i < RGB_LED_COUNT; i++) {
        esp_err_t err = led_strip_set_pixel(s_led_strip, i,
                                            scale_channel(color.red),
                                            scale_channel(color.green),
                                            scale_channel(color.blue));
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "set pixel %u failed (%s)", (unsigned)i,
                     esp_err_to_name(err));
            return err;
        }
    }

    esp_err_t err = led_strip_refresh(s_led_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "refresh failed (%s)", esp_err_to_name(err));
    }

    return err;
}

esp_err_t rgb_set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    return rgb_set_color(rgb_make_color(red, green, blue));
}

esp_err_t rgb_set_hsv(uint16_t hue, uint8_t saturation, uint8_t value)
{
    return rgb_set_color(rgb_color_from_hsv(hue, saturation, value));
}

esp_err_t rgb_off(void)
{
    if (s_led_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t err = led_strip_clear(s_led_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "clear failed (%s)", esp_err_to_name(err));
    }

    return err;
}

rgb_color_t rgb_make_color(uint8_t red, uint8_t green, uint8_t blue)
{
    return (rgb_color_t) {
        .red = red,
        .green = green,
        .blue = blue,
    };
}

rgb_color_t rgb_color_from_hsv(uint16_t hue, uint8_t saturation, uint8_t value)
{
    hue %= 360U;

    if (saturation == 0U) {
        return rgb_make_color(value, value, value);
    }

    const uint8_t region = hue / 60U;
    const uint16_t remainder = (uint16_t)((hue - (region * 60U)) * 255U / 60U);
    const uint8_t p = (uint8_t)(((uint16_t)value * (255U - saturation)) / 255U);
    const uint8_t q = (uint8_t)(((uint16_t)value *
                                (255U - ((uint16_t)saturation * remainder) / 255U)) / 255U);
    const uint8_t t = (uint8_t)(((uint16_t)value *
                                (255U - ((uint16_t)saturation * (255U - remainder)) / 255U)) / 255U);

    switch (region) {
    case 0:
        return rgb_make_color(value, t, p);
    case 1:
        return rgb_make_color(q, value, p);
    case 2:
        return rgb_make_color(p, value, t);
    case 3:
        return rgb_make_color(p, q, value);
    case 4:
        return rgb_make_color(t, p, value);
    default:
        return rgb_make_color(value, p, q);
    }
}

rgb_command_t rgb_make_off(void)
{
    return (rgb_command_t) {
        .effect = RGB_EFFECT_OFF,
        .brightness = 0,
    };
}

rgb_command_t rgb_make_solid(rgb_color_t color, uint8_t brightness)
{
    return (rgb_command_t) {
        .effect = RGB_EFFECT_SOLID,
        .color = color,
        .brightness = brightness,
    };
}

rgb_command_t rgb_make_blink(rgb_color_t color, uint8_t brightness,
                             uint32_t period_ms, uint32_t duration_ms)
{
    return (rgb_command_t) {
        .effect = RGB_EFFECT_BLINK,
        .color = color,
        .brightness = brightness,
        .period_ms = period_ms,
        .duration_ms = duration_ms,
    };
}

rgb_command_t rgb_make_breath(rgb_color_t color, uint8_t brightness,
                              uint32_t period_ms, uint32_t duration_ms)
{
    return (rgb_command_t) {
        .effect = RGB_EFFECT_BREATH,
        .color = color,
        .brightness = brightness,
        .period_ms = period_ms,
        .duration_ms = duration_ms,
    };
}
