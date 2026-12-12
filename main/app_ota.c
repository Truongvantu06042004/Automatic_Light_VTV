/* RainMaker HTTPS OTA retains the book's validation, retry and rollback workflow. */
#include "app.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_app_desc.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_rmaker_core.h"
#include "esp_rmaker_ota.h"
#include "esp_system.h"
#include <stdatomic.h>
static atomic_int total_bytes;
static bool initialized;

static void log_ota_heap(const char *phase)
{
    ESP_LOGI("ota", "%s: heap=%u, largest 8-bit block=%u", phase,
             (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

bool app_ota_get_features(sl_ota_features_t *out)
{
    const esp_app_desc_t *description = esp_app_get_description();
    return description && sl_ota_features_for_version(description->version, out);
}

static void ota_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    switch (id) {
    case RMAKER_OTA_EVENT_STARTING:
        ESP_LOGI("ota", "RainMaker OTA: starting");
        break;
    case RMAKER_OTA_EVENT_IN_PROGRESS:
        ESP_LOGI("ota", "RainMaker OTA: downloading firmware");
        break;
    case RMAKER_OTA_EVENT_SUCCESSFUL:
        ESP_LOGI("ota", "RainMaker OTA: firmware written; rebooting into the new version");
        break;
    case RMAKER_OTA_EVENT_FAILED:
        ESP_LOGE("ota", "RainMaker OTA: failed");
        break;
    case RMAKER_OTA_EVENT_REJECTED:
        ESP_LOGW("ota", "RainMaker OTA: rejected (check project name and version)");
        break;
    default:
        break;
    }
}
static esp_err_t ota_download(esp_rmaker_ota_handle_t handle, esp_rmaker_ota_data_t *data)
{
    if (app_control_flush() != ESP_OK) {
        esp_rmaker_ota_report_status(handle, OTA_STATUS_FAILED, "Cannot save light settings");
        return ESP_FAIL;
    }
    atomic_store(&total_bytes, data->filesize);
    app_set_ota(0, "RainMaker HTTPS OTA");

    /* HTTPS OTA needs one contiguous 16-KB TLS record buffer. Local Control
     * runs an HTTPS server and can fragment the small ESP32-C3 heap, so stop
     * it for the transfer. A reboot restores it after success; on failure we
     * bring it back immediately. */
    bool local_control_was_running = esp_rmaker_local_ctrl_service_started();
    if (local_control_was_running) {
        log_ota_heap("OTA before stopping Local Control");
        esp_err_t local_err = esp_rmaker_local_ctrl_disable();
        if (local_err != ESP_OK)
            ESP_LOGW("ota", "Cannot stop Local Control: %s", esp_err_to_name(local_err));
        else
            log_ota_heap("OTA after stopping Local Control");
    }

    esp_err_t err = esp_rmaker_ota_https_cb(handle, data);
    if (err != ESP_OK) {
        app_set_ota(0, "RainMaker OTA failed or deferred");
        if (local_control_was_running) {
            esp_err_t local_err = esp_rmaker_local_ctrl_enable();
            if (local_err != ESP_OK)
                ESP_LOGW("ota", "Cannot restore Local Control: %s", esp_err_to_name(local_err));
            else
                ESP_LOGI("ota", "Local Control restored after failed OTA");
        }
    } else {
        app_set_ota(100, "OTA ready; restarting");
    }
    return err;
}
static void progress_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == ESP_HTTPS_OTA_WRITE_FLASH && data) {
        int size = atomic_load(&total_bytes), written = *(int *)data;
        int percent = size > 0 ? (int)((int64_t)written * 100 / size) : 0;
        app_set_ota(percent > 99 ? 99 : percent, "Downloading RainMaker OTA");
    }
}
static esp_rmaker_ota_diag_status_t ota_diagnostics(esp_rmaker_ota_diag_priv_t *ctx, void *priv)
{
    return OTA_DIAG_STATUS_PENDING;
}
esp_err_t app_ota_init(void)
{
    sl_ota_features_t features;
    const esp_app_desc_t *description = esp_app_get_description();
    if (!description || !app_ota_get_features(&features)) {
        ESP_LOGE("ota", "Unsupported OTA demo firmware version");
        return ESP_ERR_INVALID_VERSION;
    }
    ESP_LOGI("ota", "Firmware version %s: Brightness=%s, Colour=%s", description->version,
             features.brightness ? "enabled" : "removed", features.colour ? "enabled" : "removed");

    esp_err_t err = esp_event_handler_register(ESP_HTTPS_OTA_EVENT, ESP_EVENT_ANY_ID, progress_event, NULL);
    if (err != ESP_OK)
        return err;
    err = esp_event_handler_register(RMAKER_OTA_EVENT, ESP_EVENT_ANY_ID, ota_event, NULL);
    if (err != ESP_OK)
        return err;
    esp_rmaker_ota_config_t ota = {.ota_cb = ota_download,
                                   .ota_diag = ota_diagnostics,
                                   .server_cert = ESP_RMAKER_OTA_DEFAULT_SERVER_CERT};
    err = esp_rmaker_ota_enable(&ota, OTA_USING_TOPICS);
    initialized = err == ESP_OK;
    return err;
}
void app_ota_confirm(void)
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        if (app_control_healthy() && app_cloud_initialized()) {
            esp_err_t err =
                initialized ? esp_rmaker_ota_mark_valid() : esp_ota_mark_app_valid_cancel_rollback();
            ESP_ERROR_CHECK(err);
            ESP_LOGI("ota", "Firmware confirmed after local startup checks");
        } else {
            if (initialized)
                esp_rmaker_ota_mark_invalid();
            else
                esp_ota_mark_app_invalid_rollback_and_reboot();
        }
    }
}
