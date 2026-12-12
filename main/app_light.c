/* Adapted from the book light_driver HSV conversion (Espressif, Apache-2.0).
 * PWM is replaced with WS2812 RMT. Persistence belongs to app_control only. */
#include "app.h"
#include "led_strip.h"
#include "sdkconfig.h"

static led_strip_handle_t strip;
esp_err_t app_light_init(void)
{
    led_strip_config_t cfg = {.strip_gpio_num = CONFIG_SL_LED_GPIO,
                              .max_leds = CONFIG_SL_LED_COUNT,
                              .led_model = LED_MODEL_WS2812,
                              .led_pixel_format = LED_PIXEL_FORMAT_GRB};
    led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT, .resolution_hz = 10000000, .mem_block_symbols = 64};
    esp_err_t err = led_strip_new_rmt_device(&cfg, &rmt, &strip);
    return err == ESP_OK ? led_strip_clear(strip) : err;
}

esp_err_t app_light_apply(int hue, int saturation, int brightness)
{
    if (!strip || hue < 0 || hue > 360 || saturation < 0 || saturation > 100 || brightness < 0 ||
        brightness > 100)
        return ESP_ERR_INVALID_ARG;
    /* Retain sub-percent precision when applying the physical brightness cap. */
    int h = hue % 360, hi = h / 60, f = 100 * h / 60 - 100 * hi;
    int v = brightness * 255 * CONFIG_SL_MAX_BRIGHTNESS / 10000;
    int p = v * (100 - saturation) / 100;
    int q = v * (10000 - f * saturation) / 10000;
    int t = v * (10000 - saturation * (100 - f)) / 10000;
    int r = 0, g = 0, b = 0;
    switch (hi) {
    case 0:
        r = v;
        g = t;
        b = p;
        break;
    case 1:
        r = q;
        g = v;
        b = p;
        break;
    case 2:
        r = p;
        g = v;
        b = t;
        break;
    case 3:
        r = p;
        g = q;
        b = v;
        break;
    case 4:
        r = t;
        g = p;
        b = v;
        break;
    case 5:
        r = v;
        g = p;
        b = q;
        break;
    }
    for (int i = 0; i < CONFIG_SL_LED_COUNT; i++) {
        esp_err_t err = led_strip_set_pixel(strip, i, r, g, b);
        if (err != ESP_OK)
            return err;
    }
    return led_strip_refresh(strip);
}
