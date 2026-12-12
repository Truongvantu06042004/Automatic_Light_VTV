#include "app.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#if CONFIG_SL_OLED_ENABLED
static uint8_t buffer[1024];
/* Compact 3x5 font, each row stored in 3 bits, MS row first. */
static const char glyphs[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-%/ .";
static const uint16_t font[] = {0x7b6f, 0x2492, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7249, 0x7bef,
                                0x7bcf, 0x2bed, 0x6bae, 0x7927, 0x6b6e, 0x79a7, 0x79a4, 0x796f, 0x5bed,
                                0x7497, 0x124e, 0x5bad, 0x4927, 0x5fed, 0x5ffd, 0x7b6f, 0x7be4, 0x7b7b,
                                0x7bad, 0x79cf, 0x7492, 0x5b6f, 0x5b6a, 0x5bfd, 0x5aad, 0x5a92, 0x72a7,
                                0x0410, 0x01c0, 0x52a5, 0x12a4, 0,      0x0002};
static void text(int x, int y, const char *s)
{
    for (; *s && x < 124; s++, x += 6) {
        const char *at = strchr(glyphs, *s);
        uint16_t bits = at ? font[at - glyphs] : 0;
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < 3; col++)
                if (bits & (1 << (14 - row * 3 - col))) {
                    int px = x + col, py = y + row;
                    buffer[px + (py / 8) * 128] |= 1 << (py % 8);
                }
    }
}
static esp_err_t command(const uint8_t *data, size_t n)
{
    return i2c_master_write_to_device(APP_I2C_PORT, CONFIG_SL_OLED_ADDR, data, n, pdMS_TO_TICKS(100));
}
static esp_err_t draw(void)
{
    const uint8_t pos[] = {0, 0x21, 0, 127, 0x22, 0, 7};
    esp_err_t err = command(pos, sizeof(pos));
    for (int offset = 0; offset < 1024 && err == ESP_OK; offset += 32) {
        uint8_t p[33] = {0x40};
        memcpy(p + 1, buffer + offset, 32);
        err = command(p, sizeof(p));
    }
    return err;
}
static void display_task(void *arg)
{
    bool initialized = false;
    while (true) {
        app_snapshot_t s;
        app_snapshot(&s);
        memset(buffer, 0, sizeof(buffer));
        char line[24];
        if (s.model.clock_valid) {
            time_t local = s.model.epoch + 7 * 3600;
            struct tm t;
            gmtime_r(&local, &t);
            strftime(line, sizeof(line), "%H:%M:%S", &t);
        } else
            snprintf(line, sizeof(line), "CLOCK NOT SET");
        text(0, 0, line);
        snprintf(line, sizeof(line), "%s %s", s.model.settings.mode == SL_AUTO ? "AUTO" : "MANUAL",
                 s.model.settings.power ? "ON" : "OFF");
        text(0, 10, line);
        snprintf(line, sizeof(line), "LIGHT %d%%", s.model.output_brightness);
        text(0, 20, line);
        if (s.model.settings.mode == SL_MANUAL)
            snprintf(line, sizeof(line), "LDR IDLE");
        else
            snprintf(line, sizeof(line), "LDR %d %s", s.model.ldr_raw,
                     s.model.sensor_valid ? "OK" : "ERR");
        text(0, 30, line);
        if (s.model.timer_waiting_clock)
            snprintf(line, sizeof(line), "TIMER WAIT CLOCK");
        else
            snprintf(line, sizeof(line), "OFF IN %02d:%02d:%02d", s.remaining_s / 3600,
                     s.remaining_s / 60 % 60, s.remaining_s % 60);
        text(0, 40, line);
        snprintf(line, sizeof(line), "OTA %d%% RTC %s", s.ota_percent, s.rtc_valid ? "OK" : "ERR");
        text(0, 50, line);
        if (xSemaphoreTake(app_i2c_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (!initialized) {
                const uint8_t init[] = {0,    0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0,    0x40,
                                        0x8d, 0x14, 0x20, 0,    0xa1, 0xc8, 0xda, 0x12, 0x81,
                                        0x7f, 0xd9, 0xf1, 0xdb, 0x40, 0xa4, 0xa6, 0xaf};
                initialized = command(init, sizeof(init)) == ESP_OK;
            }
            if (initialized && draw() != ESP_OK)
                initialized = false;
            xSemaphoreGive(app_i2c_mutex);
        }
        vTaskDelay(pdMS_TO_TICKS(initialized ? 500 : 3000));
    }
}
#endif
esp_err_t app_display_init(void)
{
#if CONFIG_SL_OLED_ENABLED
    return xTaskCreate(display_task, "display", 3072, NULL, 2, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
#else
    return ESP_OK;
#endif
}
