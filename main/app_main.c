/* Book startup flow, with provisioning isolated from local control. */
#include "app.h"
#include "app_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include <stdlib.h>
static const char *TAG = "smart_light";
static void network_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        app_set_wifi(false);
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        app_set_wifi(true);
}
static void provision_task(void *arg)
{
    /* MAC PoP also works on fresh boards without factory random data. */
    esp_err_t err = app_wifi_start(POP_TYPE_MAC);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "Provisioning: %s; local control remains active", esp_err_to_name(err));
    vTaskDelete(NULL);
}
static void validate_pins(void)
{
    const int pins[] = {CONFIG_SL_LED_GPIO, CONFIG_SL_POWER_GPIO, CONFIG_SL_MODE_GPIO, CONFIG_SL_POT_ADC,
                        CONFIG_SL_LDR_ADC,  CONFIG_SL_I2C_SDA,    CONFIG_SL_I2C_SCL};
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
        for (size_t j = i + 1; j < sizeof(pins) / sizeof(pins[0]); j++)
            if (pins[i] == pins[j]) {
                ESP_LOGE(TAG, "Duplicate GPIO%d", pins[i]);
                abort();
            }
}
void app_main(void)
{
    validate_pins();
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(app_pm_init());
    ESP_ERROR_CHECK(app_light_init());
    esp_err_t rtc = app_clock_init();
    if (rtc != ESP_OK)
        ESP_LOGW(TAG, "RTC unavailable/unset: %s", esp_err_to_name(rtc));
    ESP_ERROR_CHECK(app_control_init());
    app_set_rtc(rtc == ESP_OK);
    ESP_ERROR_CHECK(app_input_init());
    ESP_ERROR_CHECK(app_display_init());
    app_wifi_init();
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, network_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, network_event, NULL));
    esp_err_t cloud = app_cloud_init();
    if (cloud != ESP_OK)
        ESP_LOGE(TAG, "RainMaker initialization failed: %s; local control remains active",
                 esp_err_to_name(cloud));
    if (xTaskCreate(provision_task, "provision", 6144, NULL, 3, NULL) != pdPASS)
        ESP_LOGE(TAG, "Cannot create provisioning task");
    vTaskDelay(pdMS_TO_TICKS(5000));
    app_ota_confirm();
    while (true) {
        app_snapshot_t s;
        app_snapshot(&s);
        ESP_LOGI(TAG, "mode=%s power=%d output=%d pot=%d captured=%d ldr=%d heap=%lu",
                 s.model.settings.mode == SL_AUTO ? "AUTO" : "MANUAL", s.model.settings.power,
                 s.model.output_brightness, s.model.pot_percent, s.model.pot_captured, s.model.ldr_raw,
                 (unsigned long)esp_get_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
