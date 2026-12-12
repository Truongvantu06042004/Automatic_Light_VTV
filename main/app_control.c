#include "app.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "sdkconfig.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static const char *TAG = "control";
#define CONTROL_IDLE_WAIT_MS 100

static QueueHandle_t queue;
static SemaphoreHandle_t mutex;
static SemaphoreHandle_t command_mutex;
static app_snapshot_t state;
static atomic_bool healthy;
static atomic_uint_fast32_t last_heartbeat;
static int64_t dirty_at;
static sl_settings_t persisted;

static esp_err_t save_locked(void)
{
    if (!memcmp(&persisted, &state.model.settings, sizeof(persisted))) {
        dirty_at = 0;
        return ESP_OK;
    }
    nvs_handle_t nvs;
    esp_err_t err = nvs_open("smart_light", NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, "settings", &state.model.settings, sizeof(sl_settings_t));
        if (err == ESP_OK)
            err = nvs_commit(nvs);
        nvs_close(nvs);
    }
    state.storage_ok = err == ESP_OK;
    if (err == ESP_OK) {
        persisted = state.model.settings;
        dirty_at = 0;
    } else {
        ESP_LOGE(TAG, "Save: %s", esp_err_to_name(err));
        dirty_at = esp_timer_get_time();
    }
    return err;
}

esp_err_t app_control_flush(void)
{
    if (!mutex)
        return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(mutex, portMAX_DELAY);
    esp_err_t err = save_locked();
    xSemaphoreGive(mutex);
    return err;
}

static void control_task(void *arg)
{
    int64_t last = esp_timer_get_time();
    int old_b = -1, old_h = -1, old_s = -1;
    while (true) {
        sl_event_t e;
        /*
         * Commands wake this task immediately.  With no command, a 100-ms
         * timeout gives tickless idle a sufficiently long idle window for
         * automatic light sleep (the project requires at least 3 ticks).
         */
        bool got = xQueueReceive(queue, &e, pdMS_TO_TICKS(CONTROL_IDLE_WAIT_MS)) == pdTRUE;
        int64_t now = esp_timer_get_time();
        xSemaphoreTake(mutex, portMAX_DELAY);
        bool changed = false, critical = false;
        /* Clock-set is serialized with all other commands. */
        if (got && e.type == SL_CLOCK_SET) {
            esp_err_t err = app_clock_set(e.epoch);
            state.rtc_valid = err == ESP_OK;
            if (err != ESP_OK)
                ESP_LOGW(TAG, "RTC write: %s (system time still set)", esp_err_to_name(err));
        }
        bool was_active = state.model.timer_active, was_power = state.model.settings.power;
        changed = sl_model_tick(&state.model, now, time(NULL));
        critical = (was_active && !state.model.timer_active) || was_power != state.model.settings.power;
        if (got) {
            bool active = state.model.timer_active;
            changed |= sl_model_event(&state.model, e, now);
            critical |= e.type == SL_TIMER || e.type == SL_TIMER_CANCEL || e.type == SL_POWER ||
                        e.type == SL_TOGGLE_POWER || (active && !state.model.timer_active);
        }
        sl_model_output(&state.model, now - last);
        state.remaining_s = sl_model_remaining(&state.model, now);
        if (changed) {
            dirty_at = now;
            state.revision++;
        }
        /* Only control policy mutates settings; coalesce knob changes. */
        if (critical || (dirty_at && now - dirty_at >= 1500000))
            save_locked();
        int b = state.model.output_brightness, h = state.model.settings.hue,
            s = state.model.settings.saturation;
        xSemaphoreGive(mutex);
        if (b != old_b || h != old_h || s != old_s) {
            esp_err_t err = app_light_apply(h, s, b);
            atomic_store(&healthy, err == ESP_OK);
            if (err == ESP_OK) {
                old_b = b;
                old_h = h;
                old_s = s;
            } else
                ESP_LOGE(TAG, "LED write: %s", esp_err_to_name(err));
        }
        atomic_store(&last_heartbeat, (uint32_t)(esp_timer_get_time() / 1000));
        last = now;
    }
}

esp_err_t app_control_init(void)
{
    mutex = xSemaphoreCreateMutex();
    command_mutex = xSemaphoreCreateMutex();
    queue = xQueueCreate(32, sizeof(sl_event_t));
    if (!mutex || !queue || !command_mutex)
        return ESP_ERR_NO_MEM;
    sl_settings_t saved = {0};
    size_t size = sizeof(saved);
    nvs_handle_t nvs;
    if (nvs_open("smart_light", NVS_READONLY, &nvs) == ESP_OK) {
        if (nvs_get_blob(nvs, "settings", &saved, &size) != ESP_OK || size != sizeof(saved))
            saved.version = 0;
        nvs_close(nvs);
    }
    sl_model_init(&state.model, saved.version == 1 ? &saved : NULL);
    state.model.auto_brightness = CONFIG_SL_AUTO_FALLBACK;
    persisted = state.model.settings;
    state.storage_ok = true;
    snprintf(state.ota_status, sizeof(state.ota_status), "idle");
    return xTaskCreate(control_task, "light_control", 6144, NULL, 5, NULL) == pdPASS ? ESP_OK
                                                                                     : ESP_ERR_NO_MEM;
}

esp_err_t app_post(sl_event_t e)
{
    return app_post_batch(&e, 1);
}
esp_err_t app_post_batch(const sl_event_t *events, size_t count)
{
    if (!queue || !events || !count || count > 32)
        return ESP_ERR_INVALID_ARG;
    if (xSemaphoreTake(command_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return ESP_ERR_TIMEOUT;
    esp_err_t err = ESP_OK;
    if (uxQueueSpacesAvailable(queue) < count)
        err = ESP_ERR_TIMEOUT;
    else
        for (size_t i = 0; i < count; i++)
            xQueueSend(queue, &events[i], 0);
    xSemaphoreGive(command_mutex);
    return err;
}
void app_snapshot(app_snapshot_t *out)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    *out = state;
    xSemaphoreGive(mutex);
}
void app_set_ota(int p, const char *msg)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    state.ota_percent = p;
    snprintf(state.ota_status, sizeof(state.ota_status), "%s", msg);
    state.revision++;
    xSemaphoreGive(mutex);
}
void app_set_wifi(bool value)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    state.wifi_connected = value;
    xSemaphoreGive(mutex);
}
void app_set_rtc(bool value)
{
    xSemaphoreTake(mutex, portMAX_DELAY);
    state.rtc_valid = value;
    xSemaphoreGive(mutex);
}
bool app_control_healthy(void)
{
    uint32_t age = (uint32_t)(esp_timer_get_time() / 1000) - (uint32_t)atomic_load(&last_heartbeat);
    return atomic_load(&healthy) && age < 1000;
}
