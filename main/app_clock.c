#include "app.h"
#include "sdkconfig.h"
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

SemaphoreHandle_t app_i2c_mutex;
static int bcd(uint8_t b)
{
    return (b >> 4) * 10 + (b & 15);
}
static uint8_t to_bcd(int n)
{
    return (n / 10) * 16 + n % 10;
}

static esp_err_t rtc_read(void)
{
#if CONFIG_SL_RTC_ENABLED
    uint8_t reg = 0, buf[19];
    esp_err_t err =
        i2c_master_write_read_device(APP_I2C_PORT, 0x68, &reg, 1, buf, sizeof(buf), pdMS_TO_TICKS(100));
    if (err != ESP_OK)
        return err;
    if (buf[15] & 0x80)
        return ESP_ERR_INVALID_STATE; /* Oscillator Stop Flag */
    int hour = buf[2] & 0x40 ? bcd(buf[2] & 0x1f) % 12 + ((buf[2] & 0x20) ? 12 : 0) : bcd(buf[2] & 0x3f);
    struct tm t = {.tm_sec = bcd(buf[0] & 0x7f),
                   .tm_min = bcd(buf[1] & 0x7f),
                   .tm_hour = hour,
                   .tm_mday = bcd(buf[4] & 0x3f),
                   .tm_mon = bcd(buf[5] & 0x1f) - 1,
                   .tm_year = 100 + bcd(buf[6]),
                   .tm_isdst = 0};
    if ((buf[5] & 0x80) || t.tm_year < 124 || t.tm_year > 199 || t.tm_mon < 0 || t.tm_mon > 11 ||
        t.tm_mday < 1 || t.tm_mday > 31 || t.tm_hour > 23 || t.tm_min > 59 || t.tm_sec > 59)
        return ESP_ERR_INVALID_RESPONSE;
    time_t epoch = mktime(&t); /* TZ is UTC0; DS3231 stores UTC. */
    struct timeval tv = {.tv_sec = epoch};
    return settimeofday(&tv, NULL) == 0 ? ESP_OK : ESP_FAIL;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t app_clock_init(void)
{
    setenv("TZ", "UTC0", 1);
    tzset();
    app_i2c_mutex = xSemaphoreCreateMutex();
    if (!app_i2c_mutex)
        return ESP_ERR_NO_MEM;
    i2c_config_t cfg = {.mode = I2C_MODE_MASTER,
                        .sda_io_num = CONFIG_SL_I2C_SDA,
                        .scl_io_num = CONFIG_SL_I2C_SCL,
                        .sda_pullup_en = GPIO_PULLUP_ENABLE,
                        .scl_pullup_en = GPIO_PULLUP_ENABLE,
                        .master.clk_speed = 100000};
    esp_err_t err = i2c_param_config(APP_I2C_PORT, &cfg);
    if (err != ESP_OK)
        return err;
    err = i2c_driver_install(APP_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if (err != ESP_OK)
        return err;
    return rtc_read();
}

esp_err_t app_clock_set(int64_t epoch)
{
    if (epoch < 1704067200LL || epoch > 4102444799LL)
        return ESP_ERR_INVALID_ARG;
    struct timeval tv = {.tv_sec = epoch};
    if (settimeofday(&tv, NULL) != 0)
        return ESP_FAIL;
#if CONFIG_SL_RTC_ENABLED
    if (!app_i2c_mutex)
        return ESP_ERR_INVALID_STATE;
    time_t value = epoch;
    struct tm t;
    gmtime_r(&value, &t);
    uint8_t packet[] = {0,
                        to_bcd(t.tm_sec),
                        to_bcd(t.tm_min),
                        to_bcd(t.tm_hour),
                        to_bcd(t.tm_wday + 1),
                        to_bcd(t.tm_mday),
                        to_bcd(t.tm_mon + 1),
                        to_bcd(t.tm_year - 100)};
    xSemaphoreTake(app_i2c_mutex, portMAX_DELAY);
    esp_err_t err =
        i2c_master_write_to_device(APP_I2C_PORT, 0x68, packet, sizeof(packet), pdMS_TO_TICKS(100));
    uint8_t reg = 15, status;
    if (err == ESP_OK)
        err = i2c_master_write_read_device(APP_I2C_PORT, 0x68, &reg, 1, &status, 1, pdMS_TO_TICKS(100));
    if (err == ESP_OK) {
        uint8_t clear[] = {15, status & 0x7f};
        err = i2c_master_write_to_device(APP_I2C_PORT, 0x68, clear, 2, pdMS_TO_TICKS(100));
    }
    xSemaphoreGive(app_i2c_mutex);
    return err;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}
