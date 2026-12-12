/* Extends the RainMaker light in book/device_firmware/5_rainmaker and 7_insights.
 * Cloud callbacks only enqueue commands. The model remains the source of truth. */
#include "app.h"
#include "app_cloud_policy.h"
#include "app_remote.h"
#include "esp_log.h"
#include "esp_rmaker_core.h"
#include "esp_rmaker_mqtt.h"
#include "esp_rmaker_scenes.h"
#include "esp_rmaker_schedule.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_types.h"
#include "esp_rmaker_time_sync.h"
#include "esp_rmaker_utils.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static const char *TAG = "cloud";
static esp_rmaker_device_t *light;
static bool initialized;
static sl_ota_features_t ota_features;
#define CLOUD_STATE_CHANGE_REPORT_MS 1000
enum {
    P_POWER,
    P_MODE,
    P_BRIGHTNESS,
    P_HUE,
    P_SAT,
    P_TIMER,
    P_SCHED,
    P_ON,
    P_OFF,
    P_COUNT
};
static esp_rmaker_param_t *params[P_COUNT];

static esp_err_t bulk_write(const esp_rmaker_device_t *device, const esp_rmaker_param_write_req_t reqs[],
                            uint8_t count, void *priv, esp_rmaker_write_ctx_t *ctx)
{
    if (ctx && ctx->src == ESP_RMAKER_REQ_SRC_INIT)
        return ESP_OK;
    if (!count || count > 12)
        return ESP_ERR_INVALID_ARG;
    sl_event_t input[12], ordered[12];
    for (int i = 0; i < count; i++) {
        const esp_rmaker_param_val_t *v = &reqs[i].val;
        sl_remote_type_t type;
        int number = 0;
        const char *text = NULL;
        if (v->type == RMAKER_VAL_TYPE_BOOLEAN) {
            type = SL_REMOTE_BOOL;
            number = v->val.b;
        } else if (v->type == RMAKER_VAL_TYPE_INTEGER) {
            type = SL_REMOTE_INT;
            number = v->val.i;
        } else if (v->type == RMAKER_VAL_TYPE_STRING) {
            type = SL_REMOTE_STRING;
            text = v->val.s;
        } else
            return ESP_ERR_INVALID_ARG;
        if (!sl_remote_decode(esp_rmaker_param_get_name(reqs[i].param), type, number, text, &input[i]))
            return ESP_ERR_INVALID_ARG;
    }
    /* Explicit mode wins over brightness in a scene/bulk request; explicit power
     * is last, so OFF cancels a timer included in that same request. */
    int used = 0;
    for (int priority = 0; priority < 3; priority++)
        for (int i = 0; i < count; i++) {
            int p = input[i].type == SL_POWER ? 2 : input[i].type == SL_MODE ? 1 : 0;
            if (p == priority)
                ordered[used++] = input[i];
        }
    return app_post_batch(ordered, count);
}
static esp_err_t add_param(int id, const char *name, esp_rmaker_param_val_t value, bool writable,
                           const char *ui, int max)
{
    params[id] =
        esp_rmaker_param_create(name, NULL, value, PROP_FLAG_READ | (writable ? PROP_FLAG_WRITE : 0));
    if (!params[id])
        return ESP_ERR_NO_MEM;
    esp_err_t err = esp_rmaker_param_add_ui_type(params[id], ui);
    if (err == ESP_OK && value.type == RMAKER_VAL_TYPE_INTEGER && max > 0)
        err = esp_rmaker_param_add_bounds(params[id], esp_rmaker_int(0), esp_rmaker_int(max),
                                          esp_rmaker_int(1));
    if (err == ESP_OK)
        err = esp_rmaker_device_add_param(light, params[id]);
    return err;
}
static bool update(int id, esp_rmaker_param_val_t v, bool force)
{
    esp_rmaker_param_val_t *old = esp_rmaker_param_get_val(params[id]);
    bool same = old && old->type == v.type;
    if (same) {
        if (v.type == RMAKER_VAL_TYPE_BOOLEAN)
            same = old->val.b == v.val.b;
        else if (v.type == RMAKER_VAL_TYPE_INTEGER)
            same = old->val.i == v.val.i;
        else if (v.type == RMAKER_VAL_TYPE_STRING)
            same = old->val.s && !strcmp(old->val.s, v.val.s);
        else
            same = false;
    }
    if (same && !force)
        return false;
    esp_err_t err = esp_rmaker_param_update(params[id], v);
    if (err != ESP_OK)
        ESP_LOGW(TAG, "Update %s: %s", esp_rmaker_param_get_name(params[id]), esp_err_to_name(err));
    return err == ESP_OK;
}
static bool sync_state(const app_snapshot_t *s, bool force)
{
    const sl_model_t *m = &s->model;
    bool changed = false;
#define SYNC(id, val)                                                                                        \
    do {                                                                                                     \
        changed |= update(id, val, force);                                                                   \
    } while (0)
    SYNC(P_POWER, esp_rmaker_bool(m->settings.power));
    SYNC(P_MODE, esp_rmaker_bool(m->settings.mode == SL_AUTO));
    if (ota_features.brightness)
        SYNC(P_BRIGHTNESS, esp_rmaker_int(sl_cloud_brightness_value(m)));
    if (ota_features.colour) {
        SYNC(P_HUE, esp_rmaker_int(m->settings.hue));
        SYNC(P_SAT, esp_rmaker_int(m->settings.saturation));
    }
    SYNC(P_TIMER, esp_rmaker_int(s->remaining_s));
    SYNC(P_SCHED, esp_rmaker_bool(m->settings.schedule_enabled));
    char text[40];
    snprintf(text, sizeof(text), "%02d:%02d", m->settings.on_minute / 60, m->settings.on_minute % 60);
    SYNC(P_ON, esp_rmaker_str(text));
    snprintf(text, sizeof(text), "%02d:%02d", m->settings.off_minute / 60, m->settings.off_minute % 60);
    SYNC(P_OFF, esp_rmaker_str(text));
#undef SYNC
    return changed;
}
static void cloud_task(void *arg)
{
    bool was_connected = false, pending = false, diagnostics = false;
    TickType_t last_report = 0, last_diag = 0, last_diag_try = 0;
    uint32_t last_reported_revision = 0;
    while (true) {
        bool connected = esp_rmaker_is_mqtt_connected();
        TickType_t now = xTaskGetTickCount();
        app_snapshot_t s;
        app_snapshot(&s);
        if (sl_cloud_report_due(connected && !was_connected, now, last_report,
                                pdMS_TO_TICKS(CONFIG_SL_CLOUD_REPORT_SECONDS * 1000),
                                pdMS_TO_TICKS(CLOUD_STATE_CHANGE_REPORT_MS), last_reported_revision,
                                s.revision)) {
            pending |= sync_state(&s, connected && !was_connected);
            if (connected && pending && esp_rmaker_mqtt_is_budget_available() &&
                esp_rmaker_report_updated_params() == ESP_OK)
                pending = false;
            last_report = now;
            last_reported_revision = s.revision;
        }
        if (connected && !diagnostics &&
            (last_diag_try == 0 || now - last_diag_try >= pdMS_TO_TICKS(30000))) {
            last_diag_try = now;
            diagnostics = app_diagnostics_start() == ESP_OK;
            if (!diagnostics)
                ESP_LOGW(TAG, "Insights not ready; will retry");
        }
        /* Publish one complete state snapshot as soon as Insights comes up.
         * Subsequent snapshots are intentionally limited to one per minute so
         * the non-critical Insights store is not flooded while offline. */
        if (diagnostics && (last_diag == 0 ||
                now - last_diag >= pdMS_TO_TICKS(CONFIG_SL_DIAG_REPORT_SECONDS * 1000))) {
            app_snapshot_t s;
            app_snapshot(&s);
            app_diagnostics_sample(&s);
            last_diag = now;
        }
        was_connected = connected;
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
static void time_synced(struct timeval *tv)
{
    if (app_post((sl_event_t){.type = SL_CLOCK_SET, .epoch = tv->tv_sec}) != ESP_OK)
        ESP_LOGW(TAG, "RTC sync command queue full");
}
esp_err_t app_cloud_init(void)
{
    app_snapshot_t s;
    app_snapshot(&s);
    if (!app_ota_get_features(&ota_features)) {
        ESP_LOGE(TAG, "Unsupported OTA demo firmware version; refusing cloud startup");
        return ESP_ERR_INVALID_VERSION;
    }
    esp_rmaker_config_t cfg = {.enable_time_sync = true};
    esp_rmaker_node_t *node = esp_rmaker_node_init(&cfg, "Smart Light C3", "Lightbulb");
    if (!node)
        return ESP_FAIL;
    light = esp_rmaker_lightbulb_device_create("Light", NULL, s.model.settings.power);
    if (!light)
        return ESP_ERR_NO_MEM;
    params[P_POWER] = esp_rmaker_device_get_param_by_name(light, ESP_RMAKER_DEF_POWER_NAME);
    if (!params[P_POWER])
        return ESP_FAIL;
    esp_err_t err;
#define ADD(id, name, val, rw, ui, max)                                                                      \
    do {                                                                                                     \
        err = add_param(id, name, val, rw, ui, max);                                                         \
        if (err != ESP_OK)                                                                                   \
            return err;                                                                                      \
    } while (0)
    ADD(P_MODE, "Auto Mode", esp_rmaker_bool(s.model.settings.mode == SL_AUTO), true, ESP_RMAKER_UI_TOGGLE,
        0);
    if (ota_features.brightness) {
        params[P_BRIGHTNESS] = esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME,
                                                                  s.model.settings.manual_brightness);
        if (!params[P_BRIGHTNESS])
            return ESP_ERR_NO_MEM;
        err = esp_rmaker_device_add_param(light, params[P_BRIGHTNESS]);
        if (err != ESP_OK)
            return err;
    }
    if (ota_features.colour) {
        params[P_HUE] = esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, s.model.settings.hue);
        params[P_SAT] =
            esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, s.model.settings.saturation);
        for (int i = P_HUE; i <= P_SAT; i++) {
            if (!params[i])
                return ESP_ERR_NO_MEM;
            err = esp_rmaker_device_add_param(light, params[i]);
            if (err != ESP_OK)
                return err;
        }
    }
    ADD(P_TIMER, "Countdown Seconds", esp_rmaker_int(s.remaining_s), true, ESP_RMAKER_UI_TEXT, 604800);
    ADD(P_SCHED, "Daily Schedule", esp_rmaker_bool(s.model.settings.schedule_enabled), true,
        ESP_RMAKER_UI_TOGGLE, 0);
    char text[32];
    snprintf(text, sizeof(text), "%02d:%02d", s.model.settings.on_minute / 60,
             s.model.settings.on_minute % 60);
    ADD(P_ON, "On Time", esp_rmaker_str(text), true, ESP_RMAKER_UI_TEXT, 0);
    snprintf(text, sizeof(text), "%02d:%02d", s.model.settings.off_minute / 60,
             s.model.settings.off_minute % 60);
    ADD(P_OFF, "Off Time", esp_rmaker_str(text), true, ESP_RMAKER_UI_TEXT, 0);
#undef ADD
    err = esp_rmaker_device_add_bulk_cb(light, bulk_write, NULL);
    if (err != ESP_OK)
        return err;
    err = esp_rmaker_node_add_device(node, light);
    if (err != ESP_OK)
        return err;
    esp_rmaker_time_config_t time_cfg = {.sync_time_cb = time_synced};
    err = esp_rmaker_time_sync_init(&time_cfg);
    if (err != ESP_OK)
        return err;
    err = esp_rmaker_timezone_service_enable();
    if (err != ESP_OK)
        return err;
    err = esp_rmaker_schedule_enable();
    if (err != ESP_OK)
        return err;
    err = esp_rmaker_scenes_enable();
    if (err != ESP_OK)
        return err;
    esp_rmaker_system_serv_config_t system = {
        .flags = SYSTEM_SERV_FLAGS_ALL, .reboot_seconds = 2, .reset_seconds = 2, .reset_reboot_seconds = 2};
    err = esp_rmaker_system_service_enable(&system);
    if (err != ESP_OK)
        return err;
    err = app_ota_init();
    if (err != ESP_OK)
        return err;
    err = esp_rmaker_start();
    if (err != ESP_OK)
        return err;
    if (xTaskCreate(cloud_task, "cloud_bridge", 6144, NULL, 2, NULL) != pdPASS)
        return ESP_ERR_NO_MEM;
    initialized = true;
    return ESP_OK;
}
bool app_cloud_initialized(void)
{
    return initialized;
}
void app_cloud_reset(bool factory)
{
    if (!factory)
        app_control_flush();
    if (factory)
        esp_rmaker_factory_reset(2, 2);
    else
        esp_rmaker_wifi_reset(2, 2);
}
