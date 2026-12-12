/* MQTT transport follows book 7_insights/rmaker_app_insights. */
#include "app.h"
#include "app_cloud_policy.h"

#include <inttypes.h>

#include "esp_diagnostics.h"
#include "esp_diagnostics_metrics.h"
#include "esp_diagnostics_variables.h"
#include "esp_insights.h"
#include "esp_log.h"
#include "esp_rmaker_common_events.h"
#include "esp_rmaker_core.h"
#include "esp_rmaker_mqtt.h"
#include "sdkconfig.h"

#define TAG "insights"

typedef struct {
    const char *key;
    const char *label;
    const char *path;
    const char *unit;
    esp_diag_data_type_t type;
} telemetry_meta_t;

static bool ready;
static bool transport_registered;

static int send_data(void *data, size_t len)
{
    if (!data || !esp_rmaker_is_mqtt_connected() || !esp_rmaker_mqtt_is_budget_available())
        return -1;

    char topic[128];
    int msg_id = -1;
    esp_rmaker_create_mqtt_topic(topic, sizeof(topic), "diagnostics/from-node",
                                  "insights_message_delivery");
    if (esp_rmaker_mqtt_publish(topic, data, len, RMAKER_MQTT_QOS1, &msg_id) != ESP_OK)
        return -1;
    return msg_id;
}

static void delivery_event(void *arg, esp_event_base_t base, int32_t id, void *event_data)
{
    (void)arg;
    (void)base;
    if (!ready || !event_data)
        return;

    esp_insights_transport_event_data_t data = {.msg_id = *(int *)event_data};
    if (id == RMAKER_MQTT_EVENT_PUBLISHED)
        esp_event_post(INSIGHTS_EVENT, INSIGHTS_EVENT_TRANSPORT_SEND_SUCCESS, &data, sizeof(data), 0);
#ifdef CONFIG_MQTT_REPORT_DELETED_MESSAGES
    else if (id == RMAKER_MQTT_EVENT_MSG_DELETED)
        esp_event_post(INSIGHTS_EVENT, INSIGHTS_EVENT_TRANSPORT_SEND_FAILED, &data, sizeof(data), 0);
#endif
}

static void log_metadata_error(const char *kind, const char *key, esp_err_t err)
{
    if (err != ESP_OK)
        ESP_LOGW(TAG, "%s %s: %s", kind, key, esp_err_to_name(err));
}

#if CONFIG_DIAG_ENABLE_VARIABLES
static const telemetry_meta_t smart_light_variables[] = {
    {"sl_mode", "Control mode", "Smart Light.Control", NULL, ESP_DIAG_DATA_TYPE_STR},
    {"sl_power", "Light power", "Smart Light.Control", NULL, ESP_DIAG_DATA_TYPE_STR},
    {"sl_brightness", "Brightness", "Smart Light.Output", "%", ESP_DIAG_DATA_TYPE_UINT},
    {"sl_hue", "Hue", "Smart Light.Colour", "degrees", ESP_DIAG_DATA_TYPE_UINT},
    {"sl_saturation", "Saturation", "Smart Light.Colour", "%", ESP_DIAG_DATA_TYPE_UINT},
    {"sl_sleep_pct", "Recent light sleep", "Smart Light.Power", "%", ESP_DIAG_DATA_TYPE_UINT},
};

static void register_variables(void)
{
    for (size_t i = 0; i < sizeof(smart_light_variables) / sizeof(smart_light_variables[0]); i++) {
        const telemetry_meta_t *meta = &smart_light_variables[i];
        esp_err_t err = esp_diag_variable_register("smart_light", meta->key, meta->label, meta->path,
                                                    meta->type);
        log_metadata_error("Variable", meta->key, err);
        if (err == ESP_OK && meta->unit)
            log_metadata_error("Variable unit", meta->key,
                               esp_diag_variable_add_unit(meta->key, meta->unit));
    }
}
#endif

#if CONFIG_DIAG_ENABLE_METRICS
static const telemetry_meta_t smart_light_metrics[] = {
    {"sl_metric_brightness", "Brightness", "Smart Light.Output", "%", ESP_DIAG_DATA_TYPE_UINT},
    {"sl_metric_hue", "Hue", "Smart Light.Colour", "degrees", ESP_DIAG_DATA_TYPE_UINT},
    {"sl_metric_sleep_pct", "Recent light sleep", "Smart Light.Power", "%", ESP_DIAG_DATA_TYPE_UINT},
};

static void register_metrics(void)
{
    for (size_t i = 0; i < sizeof(smart_light_metrics) / sizeof(smart_light_metrics[0]); i++) {
        const telemetry_meta_t *meta = &smart_light_metrics[i];
        esp_err_t err = esp_diag_metrics_register("smart_light", meta->key, meta->label, meta->path,
                                                   meta->type);
        log_metadata_error("Metric", meta->key, err);
        if (err == ESP_OK && meta->unit)
            log_metadata_error("Metric unit", meta->key, esp_diag_metrics_add_unit(meta->key, meta->unit));
    }
}
#endif

esp_err_t app_diagnostics_start(void)
{
#if CONFIG_ESP_INSIGHTS_ENABLED
    if (ready)
        return ESP_OK;

    if (!transport_registered) {
        esp_insights_transport_config_t transport = {.callbacks.data_send = send_data};
        esp_err_t err = esp_insights_transport_register(&transport);
        if (err != ESP_OK)
            return err;
        err = esp_event_handler_register(RMAKER_COMMON_EVENT, ESP_EVENT_ANY_ID, delivery_event, NULL);
        if (err != ESP_OK)
            return err;
        transport_registered = true;
    }

    esp_insights_config_t cfg = {
        .node_id = esp_rmaker_get_node_id(),
        .alloc_ext_ram = false,
        .log_type = ESP_DIAG_LOG_TYPE_ERROR | ESP_DIAG_LOG_TYPE_WARNING | ESP_DIAG_LOG_TYPE_EVENT,
    };
    esp_err_t err = esp_insights_enable(&cfg);
    if (err != ESP_OK)
        return err;

#if CONFIG_DIAG_ENABLE_VARIABLES
    register_variables();
#endif
#if CONFIG_DIAG_ENABLE_METRICS
    register_metrics();
#endif
    err = esp_insights_cmd_resp_enable();
    if (err != ESP_OK)
        ESP_LOGW(TAG, "Command response: %s", esp_err_to_name(err));

    ready = true;
    ESP_LOGI(TAG, "Insights enabled: %u Smart Light Variables, %u Smart Light Metrics",
#if CONFIG_DIAG_ENABLE_VARIABLES
             (unsigned)(sizeof(smart_light_variables) / sizeof(smart_light_variables[0])),
#else
             0U,
#endif
#if CONFIG_DIAG_ENABLE_METRICS
             (unsigned)(sizeof(smart_light_metrics) / sizeof(smart_light_metrics[0]))
#else
             0U
#endif
    );
    ESP_DIAG_EVENT("smart_light", "RainMaker Insights enabled");
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

void app_diagnostics_sample(const app_snapshot_t *s)
{
    if (!ready || !s)
        return;

    const sl_model_t *m = &s->model;
    uint32_t variable_ok = 0;
    uint32_t variable_failed = 0;
    uint32_t metric_ok = 0;
    uint32_t metric_failed = 0;
#define DIAG_RECORD_WRITE(expr, ok_count, fail_count) do { \
        if ((expr) == ESP_OK) { \
            (ok_count)++; \
        } else { \
            (fail_count)++; \
        } \
    } while (0)

#if CONFIG_DIAG_ENABLE_VARIABLES
    DIAG_RECORD_WRITE(esp_diag_variable_add_str("sl_mode", sl_cloud_mode_text(m)), variable_ok, variable_failed);
    DIAG_RECORD_WRITE(esp_diag_variable_add_str("sl_power", sl_cloud_power_text(m)), variable_ok, variable_failed);
    DIAG_RECORD_WRITE(esp_diag_variable_add_uint("sl_brightness", sl_cloud_brightness_value(m)), variable_ok, variable_failed);
    DIAG_RECORD_WRITE(esp_diag_variable_add_uint("sl_hue", m->settings.hue), variable_ok, variable_failed);
    DIAG_RECORD_WRITE(esp_diag_variable_add_uint("sl_saturation", m->settings.saturation), variable_ok, variable_failed);
    DIAG_RECORD_WRITE(esp_diag_variable_add_uint("sl_sleep_pct", app_pm_get_light_sleep_percent()), variable_ok, variable_failed);
#endif

#if CONFIG_DIAG_ENABLE_METRICS
    DIAG_RECORD_WRITE(esp_diag_metrics_add_uint("sl_metric_brightness", sl_cloud_brightness_value(m)), metric_ok, metric_failed);
    DIAG_RECORD_WRITE(esp_diag_metrics_add_uint("sl_metric_hue", m->settings.hue), metric_ok, metric_failed);
    DIAG_RECORD_WRITE(esp_diag_metrics_add_uint("sl_metric_sleep_pct", app_pm_get_light_sleep_percent()), metric_ok, metric_failed);
#endif

    esp_err_t send_err = esp_insights_send_data();
    ESP_LOGI(TAG, "Insights sample: vars %" PRIu32 "/%" PRIu32 " metrics %" PRIu32 "/%" PRIu32
             " | queue=%s | mode=%s power=%s output=%d hue=%d sat=%d sleep=%u%%",
             variable_ok, variable_ok + variable_failed, metric_ok, metric_ok + metric_failed,
             esp_err_to_name(send_err), sl_cloud_mode_text(m), sl_cloud_power_text(m),
             sl_cloud_brightness_value(m), m->settings.hue,
             m->settings.saturation, (unsigned)app_pm_get_light_sleep_percent());
#undef DIAG_RECORD_WRITE
}
