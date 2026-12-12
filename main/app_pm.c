/* Aggregated automatic-light-sleep statistics for serial-monitor demos. */
#include "app.h"

#include <inttypes.h>
#include <stdio.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define PM_MONITOR_PERIOD_MS 10000
#define PM_MONITOR_STACK_SIZE 4096
#define PM_CPU_MAX_MHZ       160
#define PM_CPU_MIN_MHZ       40

static const char *TAG = "app-pm";

#if CONFIG_PM_ENABLE && CONFIG_PM_LIGHT_SLEEP_CALLBACKS

/* The callbacks run in Idle-task context, so they only update 32-bit counters. */
static volatile uint32_t s_sleep_enter_count;
static volatile uint32_t s_sleep_exit_count;
static volatile uint32_t s_sleep_total_us;
static volatile uint32_t s_sleep_zero_count;
static volatile uint32_t s_last_sleep_percent;

static esp_err_t IRAM_ATTR on_light_sleep_enter(int64_t sleep_time_us, void *arg)
{
    (void)sleep_time_us;
    (void)arg;
    s_sleep_enter_count++;
    return ESP_OK;
}

static esp_err_t IRAM_ATTR on_light_sleep_exit(int64_t sleep_time_us, void *arg)
{
    (void)arg;
    s_sleep_exit_count++;
    if (sleep_time_us > 0) {
        s_sleep_total_us += (uint32_t)sleep_time_us;
    } else {
        s_sleep_zero_count++;
    }
    return ESP_OK;
}

static void pm_monitor_task(void *arg)
{
    (void)arg;
    uint64_t last_wall_us = esp_timer_get_time();
    uint32_t last_enter = 0;
    uint32_t last_exit = 0;
    uint32_t last_total_us = 0;
    uint32_t last_zero = 0;

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(PM_MONITOR_PERIOD_MS));

        uint64_t now_us = esp_timer_get_time();
        uint32_t wall_us = (uint32_t)(now_us - last_wall_us);
        last_wall_us = now_us;

        uint32_t enter = s_sleep_enter_count;
        uint32_t exit_count = s_sleep_exit_count;
        uint32_t total_us = s_sleep_total_us;
        uint32_t zero = s_sleep_zero_count;

        uint32_t delta_enter = enter - last_enter;
        uint32_t delta_exit = exit_count - last_exit;
        uint32_t delta_total_us = total_us - last_total_us;
        uint32_t delta_zero = zero - last_zero;
        uint32_t completed = delta_exit - delta_zero;
        uint32_t percent = wall_us ? (uint32_t)((uint64_t)delta_total_us * 100U / wall_us) : 0;
        uint32_t average_ms = completed ? (delta_total_us / completed) / 1000U : 0;

        s_last_sleep_percent = percent;

        last_enter = enter;
        last_exit = exit_count;
        last_total_us = total_us;
        last_zero = zero;

        ESP_LOGI(TAG,
                 "Light sleep: enter +%" PRIu32 " | exit +%" PRIu32
                 " | slept %" PRIu32 " ms / %" PRIu32 " ms = %" PRIu32 "%%"
                 " | avg %" PRIu32 " ms | zero %" PRIu32,
                 delta_enter, delta_exit, delta_total_us / 1000U, wall_us / 1000U, percent,
                 average_ms, delta_zero);

        if (delta_exit == 0) {
            ESP_LOGW(TAG, "No completed automatic light sleep in this 10-second window; active PM locks:");
            esp_pm_dump_locks(stdout);
        }
    }
}

esp_err_t app_pm_init(void)
{
    esp_pm_sleep_cbs_register_config_t callbacks = {
        .enter_cb = on_light_sleep_enter,
        .exit_cb = on_light_sleep_exit,
    };
    esp_err_t err = esp_pm_light_sleep_register_cbs(&callbacks);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Light-sleep callback registration failed: %s", esp_err_to_name(err));
        return err;
    }

    esp_pm_config_t config = {
        .max_freq_mhz = PM_CPU_MAX_MHZ,
        .min_freq_mhz = PM_CPU_MIN_MHZ,
        .light_sleep_enable = true,
    };
    err = esp_pm_configure(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Power-management configuration failed: %s", esp_err_to_name(err));
        return err;
    }

    if (xTaskCreate(pm_monitor_task, "pm_monitor", PM_MONITOR_STACK_SIZE, NULL, 1, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Cannot create light-sleep monitor task");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Power management: CPU %d-%d MHz; automatic light-sleep monitor enabled",
             PM_CPU_MIN_MHZ, PM_CPU_MAX_MHZ);
    return ESP_OK;
}

uint32_t app_pm_get_light_sleep_percent(void)
{
    return s_last_sleep_percent;
}

#else

esp_err_t app_pm_init(void)
{
    ESP_LOGE(TAG, "Light-sleep monitor needs CONFIG_PM_ENABLE and CONFIG_PM_LIGHT_SLEEP_CALLBACKS");
    return ESP_ERR_NOT_SUPPORTED;
}

uint32_t app_pm_get_light_sleep_percent(void)
{
    return 0;
}

#endif
