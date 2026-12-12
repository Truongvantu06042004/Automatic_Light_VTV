#pragma once
#include "app_feature_policy.h"
#include "app_model.h"
#include "driver/i2c.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

typedef struct {
    sl_model_t model;
    int remaining_s;
    bool rtc_valid, wifi_connected, storage_ok;
    int ota_percent;
    char ota_status[96];
    uint32_t revision;
} app_snapshot_t;

esp_err_t app_control_init(void);
esp_err_t app_post(sl_event_t e);
esp_err_t app_post_batch(const sl_event_t *events, size_t count);
void app_snapshot(app_snapshot_t *out);
void app_set_ota(int percent, const char *message);
void app_set_wifi(bool connected);
void app_set_rtc(bool valid);
bool app_control_healthy(void);
esp_err_t app_control_flush(void);
esp_err_t app_light_init(void);
esp_err_t app_light_apply(int hue, int saturation, int brightness);
esp_err_t app_input_init(void);
esp_err_t app_clock_init(void);
esp_err_t app_clock_set(int64_t utc_epoch);
esp_err_t app_display_init(void);
esp_err_t app_cloud_init(void);
bool app_cloud_initialized(void);
void app_cloud_reset(bool factory);
esp_err_t app_diagnostics_start(void);
void app_diagnostics_sample(const app_snapshot_t *snapshot);
esp_err_t app_ota_init(void);
bool app_ota_get_features(sl_ota_features_t *out);
void app_ota_confirm(void);
esp_err_t app_pm_init(void);
uint32_t app_pm_get_light_sleep_percent(void);
extern SemaphoreHandle_t app_i2c_mutex;
#define APP_I2C_PORT I2C_NUM_0
