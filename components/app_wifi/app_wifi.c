/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>

#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_idf_version.h>
#include <esp_err.h>

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4, 1, 0)
#define ESP_NETIF_SUPPORTED
#endif

#ifdef ESP_NETIF_SUPPORTED
#include <esp_netif.h>
#else
#include <tcpip_adapter.h>
#endif

/* Use network_provisioning instead of wifi_provisioning */
#include <network_provisioning/manager.h>

#ifdef CONFIG_APP_WIFI_PROV_TRANSPORT_BLE
#include <network_provisioning/scheme_ble.h>
#else
#include <network_provisioning/scheme_softap.h>
#endif

#include <qrcode.h>
#include <nvs.h>
#include <nvs_flash.h>

#include "app_wifi.h"

static const char *TAG = "app_wifi";

static const int WIFI_CONNECTED_EVENT = BIT0;
static EventGroupHandle_t wifi_event_group;

#define PROV_QR_VERSION       "v1"
#define PROV_TRANSPORT_SOFTAP "softap"
#define PROV_TRANSPORT_BLE    "ble"
#define QRCODE_BASE_URL       "https://rainmaker.espressif.com/qrcode.html"

#define CREDENTIALS_NAMESPACE "rmaker_creds"
#define RANDOM_NVS_KEY        "random"


#ifdef CONFIG_APP_WIFI_SHOW_DEMO_INTRO_TEXT

#define ESP_RAINMAKER_GITHUB_EXAMPLES_PATH \
    "https://github.com/espressif/esp-rainmaker/blob/master/examples"

#define ESP_RAINMAKER_INTRO_LINK \
    "https://rainmaker.espressif.com"

#define ESP_RMAKER_PHONE_APP_LINK \
    "http://bit.ly/esp-rmaker"

static char esp_rainmaker_ascii_art[] =
"  ______  _____ _____    _____            _____ _   _ __  __          _  ________ _____\n"
" |  ____|/ ____|  __ \\  |  __ \\     /\\   |_   _| \\ | |  \\/  |   /\\   | |/ /  ____|  __ \\\n"
" | |__  | (___ | |__) | | |__) |   /  \\    | | |  \\| | \\  / |  /  \\  | ' /| |__  | |__) |\n"
" |  __|  \\___ \\|  ___/  |  _  /   / /\\ \\   | | | . ` | |\\/| | / /\\ \\ |  < |  __| |  _  /\n"
" | |____ ____) | |      | | \\ \\  / ____ \\ _| |_| |\\  | |  | |/ ____ \\| . \\| |____| | \\ \\\n"
" |______|_____/|_|      |_|  \\_\\/_/    \\_\\_____|_| \\_|_|  |_/_/    \\_\\_|\\_\\______|_|  \\_\\\n";

static void intro_print(bool provisioned)
{
    printf("####################################################################################################\n");
    printf("%s\n", esp_rainmaker_ascii_art);

    printf("Welcome to ESP RainMaker %s demo application!\n",
           RMAKER_DEMO_PROJECT_NAME);

    if (!provisioned) {
        printf("Follow these steps to get started:\n");

        printf("1. Download the ESP RainMaker phone app by visiting this link from your phone's browser:\n\n");
        printf("   %s\n\n", ESP_RMAKER_PHONE_APP_LINK);

        printf("2. Sign up and follow the steps on screen to add the device to your Wi-Fi network.\n");

        printf("3. You are now ready to use the device and control it locally as well as remotely.\n");
        printf("   You can also use the Boot button on the board to control your device.\n");
    }

    printf("\nIf you want to reset Wi-Fi credentials, or reset to factory, press and hold the Boot button.\n");

    printf("\nThis application uses ESP RainMaker, which is based on ESP IDF.\n");

    printf("Check out the source code for this application here:\n   %s/%s\n",
           ESP_RAINMAKER_GITHUB_EXAMPLES_PATH,
           RMAKER_DEMO_PROJECT_NAME);

    printf("\nPlease visit %s for additional information.\n\n",
           ESP_RAINMAKER_INTRO_LINK);

    printf("####################################################################################################\n");
}

#else

static void intro_print(bool provisioned)
{
    (void)provisioned;
}

#endif /* CONFIG_APP_WIFI_SHOW_DEMO_INTRO_TEXT */


/* Generate the provisioning QR code */
static void app_wifi_print_qr(const char *name,
                              const char *pop,
                              const char *transport)
{
    if (name == NULL || pop == NULL || transport == NULL) {
        ESP_LOGW(TAG, "Cannot generate QR code payload. Data missing.");
        return;
    }

    char payload[150];

    snprintf(payload, sizeof(payload),
             "{\"ver\":\"%s\",\"name\":\"%s\",\"pop\":\"%s\",\"transport\":\"%s\"}",
             PROV_QR_VERSION,
             name,
             pop,
             transport);

#ifdef CONFIG_APP_WIFI_PROV_SHOW_QR

    ESP_LOGI(TAG,
             "Scan this QR code from the ESP RainMaker phone app for Provisioning.");

    esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();

    esp_err_t err = esp_qrcode_generate(&cfg, payload);

    if (err != ESP_OK) {
        ESP_LOGE(TAG,
                 "Failed to generate QR code: %s",
                 esp_err_to_name(err));
    }

#endif /* CONFIG_APP_WIFI_PROV_SHOW_QR */

    ESP_LOGI(TAG,
             "If QR code is not visible, copy paste the below URL in a browser.\n%s?data=%s",
             QRCODE_BASE_URL,
             payload);
}


/* Handle Wi-Fi, IP and provisioning events */
static void event_handler(void *arg,
                          esp_event_base_t event_base,
                          int32_t event_id,
                          void *event_data)
{
    (void)arg;

    if (event_base == NETWORK_PROV_EVENT) {
        switch (event_id) {

        case NETWORK_PROV_START:
            ESP_LOGI(TAG, "Provisioning started");
            break;

        case NETWORK_PROV_WIFI_CRED_RECV: {
            wifi_sta_config_t *wifi_sta_cfg =
                (wifi_sta_config_t *)event_data;

            ESP_LOGI(TAG,
                     "Received Wi-Fi credentials for SSID: %.32s",
                     (const char *)wifi_sta_cfg->ssid);
            break;
        }

        case NETWORK_PROV_WIFI_CRED_FAIL: {
            network_prov_wifi_sta_fail_reason_t *reason =
                (network_prov_wifi_sta_fail_reason_t *)event_data;

            ESP_LOGE(TAG,
                     "Provisioning failed!\n\tReason : %s"
                     "\n\tPlease reset to factory and retry provisioning",
                     (*reason == NETWORK_PROV_WIFI_STA_AUTH_ERROR)
                         ? "Wi-Fi station authentication failed"
                         : "Wi-Fi access-point not found");
            break;
        }

        case NETWORK_PROV_WIFI_CRED_SUCCESS:
            ESP_LOGI(TAG, "Provisioning successful");
            break;

        case NETWORK_PROV_END:
            network_prov_mgr_deinit();
            break;

        default:
            break;
        }
    }

    else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    }

    else if (event_base == IP_EVENT &&
             event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event =
            (ip_event_got_ip_t *)event_data;

        ESP_LOGI(TAG,
                 "Connected with IP Address: " IPSTR,
                 IP2STR(&event->ip_info.ip));

        /* Notify the application that Wi-Fi is connected */
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_EVENT);
    }

    else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG,
                 "Disconnected. Connecting to the AP again...");

        esp_wifi_connect();
    }
}


/* Start Wi-Fi in station mode */
static void wifi_init_sta(void)
{
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}


/* Read random bytes stored in NVS */
static esp_err_t read_random_bytes_from_nvs(uint8_t **random_bytes,
                                           size_t *len)
{
    if (random_bytes == NULL || len == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *random_bytes = NULL;
    *len = 0;

    nvs_handle_t handle;

    esp_err_t err = nvs_open_from_partition(
        CONFIG_ESP_RMAKER_FACTORY_PARTITION_NAME,
        CREDENTIALS_NAMESPACE,
        NVS_READONLY,
        &handle);

    if (err != ESP_OK) {
        ESP_LOGD(TAG,
                 "NVS open for %s/%s/%s failed: %s",
                 CONFIG_ESP_RMAKER_FACTORY_PARTITION_NAME,
                 CREDENTIALS_NAMESPACE,
                 RANDOM_NVS_KEY,
                 esp_err_to_name(err));

        return ESP_FAIL;
    }

    err = nvs_get_blob(handle, RANDOM_NVS_KEY, NULL, len);

    if (err != ESP_OK) {
        ESP_LOGD(TAG,
                 "Failed to read NVS key %s: %s",
                 RANDOM_NVS_KEY,
                 esp_err_to_name(err));

        nvs_close(handle);
        return ESP_ERR_NOT_FOUND;
    }

    *random_bytes = calloc(*len, sizeof(uint8_t));

    if (*random_bytes == NULL) {
        nvs_close(handle);
        return ESP_ERR_NO_MEM;
    }

    err = nvs_get_blob(handle, RANDOM_NVS_KEY, *random_bytes, len);

    nvs_close(handle);

    if (err != ESP_OK) {
        free(*random_bytes);
        *random_bytes = NULL;
        *len = 0;
        return err;
    }

    return ESP_OK;
}


/* Generate the provisioning service name */
static esp_err_t get_device_service_name(char *service_name,
                                         size_t max)
{
    if (service_name == NULL || max == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t *nvs_random = NULL;
    size_t nvs_random_size = 0;

    const char *ssid_prefix = "PROV_";

    esp_err_t err = read_random_bytes_from_nvs(
        &nvs_random,
        &nvs_random_size);

    if (err != ESP_OK || nvs_random_size < 3) {
        uint8_t eth_mac[6];

        esp_err_t mac_err = esp_wifi_get_mac(WIFI_IF_STA, eth_mac);

        if (mac_err != ESP_OK) {
            free(nvs_random);
            return mac_err;
        }

        snprintf(service_name, max,
                 "%s%02x%02x%02x",
                 ssid_prefix,
                 eth_mac[3],
                 eth_mac[4],
                 eth_mac[5]);
    } else {
        snprintf(service_name, max,
                 "%s%02x%02x%02x",
                 ssid_prefix,
                 nvs_random[nvs_random_size - 3],
                 nvs_random[nvs_random_size - 2],
                 nvs_random[nvs_random_size - 1]);
    }

    free(nvs_random);

    return ESP_OK;
}


/* Generate the Proof of Possession (PoP) */
static esp_err_t get_device_pop(char *pop,
                                size_t max,
                                app_wifi_pop_type_t pop_type)
{
    if (pop == NULL || max == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    if (pop_type == POP_TYPE_MAC) {
        uint8_t eth_mac[6];

        esp_err_t err = esp_wifi_get_mac(WIFI_IF_STA, eth_mac);

        if (err != ESP_OK) {
            return err;
        }

        snprintf(pop, max,
                 "%02x%02x%02x%02x",
                 eth_mac[2],
                 eth_mac[3],
                 eth_mac[4],
                 eth_mac[5]);

        return ESP_OK;
    }

    if (pop_type == POP_TYPE_RANDOM) {
        uint8_t *nvs_random = NULL;
        size_t nvs_random_size = 0;

        esp_err_t err = read_random_bytes_from_nvs(
            &nvs_random,
            &nvs_random_size);

        if (err != ESP_OK) {
            return err;
        }

        if (nvs_random_size < 4) {
            free(nvs_random);
            return ESP_ERR_NOT_FOUND;
        }

        snprintf(pop, max,
                 "%02x%02x%02x%02x",
                 nvs_random[0],
                 nvs_random[1],
                 nvs_random[2],
                 nvs_random[3]);

        free(nvs_random);

        return ESP_OK;
    }

    return ESP_ERR_INVALID_ARG;
}


/* Initialize network interfaces, event loop and Wi-Fi */
void app_wifi_init(void)
{
#ifdef ESP_NETIF_SUPPORTED
    ESP_ERROR_CHECK(esp_netif_init());
#else
    tcpip_adapter_init();
#endif

    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_event_group = xEventGroupCreate();

    if (wifi_event_group == NULL) {
        ESP_LOGE(TAG, "Failed to create Wi-Fi event group");
        abort();
    }

    /* Register provisioning event handler */
    ESP_ERROR_CHECK(esp_event_handler_register(
        NETWORK_PROV_EVENT,
        ESP_EVENT_ANY_ID,
        &event_handler,
        NULL));

    /* Register Wi-Fi event handler */
    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT,
        ESP_EVENT_ANY_ID,
        &event_handler,
        NULL));

    /* Register IP event handler */
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        &event_handler,
        NULL));

#ifdef ESP_NETIF_SUPPORTED
    esp_netif_create_default_wifi_sta();
#endif

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
}


/* Start provisioning or connect to the previously configured Wi-Fi */
esp_err_t app_wifi_start(app_wifi_pop_type_t pop_type)
{
    network_prov_mgr_config_t config = {
#ifdef CONFIG_APP_WIFI_PROV_TRANSPORT_BLE
        .scheme = network_prov_scheme_ble,
        .scheme_event_handler =
            NETWORK_PROV_SCHEME_BLE_EVENT_HANDLER_FREE_BTDM
#else
        .scheme = network_prov_scheme_softap,
        .scheme_event_handler = NETWORK_PROV_EVENT_HANDLER_NONE
#endif
    };

    ESP_ERROR_CHECK(network_prov_mgr_init(config));

    bool provisioned = false;

    /* Check whether the device already has Wi-Fi credentials */
    network_prov_mgr_is_wifi_provisioned(&provisioned);

    if (!provisioned) {
        ESP_LOGI(TAG, "Starting provisioning");

#ifdef ESP_NETIF_SUPPORTED
        esp_netif_create_default_wifi_ap();
#endif

        char service_name[12];

        esp_err_t err = get_device_service_name(
            service_name,
            sizeof(service_name));

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to get provisioning service name: %s",
                     esp_err_to_name(err));
            network_prov_mgr_deinit();
            return err;
        }

        /*
         * Security level 1 uses secure communication with PoP.
         */
        network_prov_security_t security = NETWORK_PROV_SECURITY_1;

        char pop[9];

        err = get_device_pop(pop, sizeof(pop), pop_type);

        if (err != ESP_OK) {
            ESP_LOGE(TAG,
                     "Failed to get PoP. Error: %s. "
                     "Please check NVS or device claiming configuration.",
                     esp_err_to_name(err));

            network_prov_mgr_deinit();
            return err;
        }

        /*
         * The network_provisioning API expects security parameters
         * as a pointer. For Security 1, the PoP string is supplied.
         */
        network_prov_security1_params_t *sec_params = pop;

        /*
         * NULL means an open SoftAP network.
         * This parameter is ignored when using BLE transport.
         */
        const char *service_key = NULL;

#ifdef CONFIG_APP_WIFI_PROV_TRANSPORT_BLE

        uint8_t custom_service_uuid[] = {
            0xb4, 0xdf, 0x5a, 0x1c,
            0x3f, 0x6b, 0xf4, 0xbf,
            0xea, 0x4a, 0x82, 0x03,
            0x04, 0x90, 0x1a, 0x02,
        };

        err = network_prov_scheme_ble_set_service_uuid(
            custom_service_uuid);

        if (err != ESP_OK) {
            ESP_LOGE(TAG,
                     "network_prov_scheme_ble_set_service_uuid failed: %s",
                     esp_err_to_name(err));

            network_prov_mgr_deinit();
            return err;
        }

#endif /* CONFIG_APP_WIFI_PROV_TRANSPORT_BLE */

        /* Start the provisioning service */
        err = network_prov_mgr_start_provisioning(
            security,
            (const void *)sec_params,
            service_name,
            service_key);

        if (err != ESP_OK) {
            ESP_LOGE(TAG,
                     "Failed to start provisioning: %s",
                     esp_err_to_name(err));

            network_prov_mgr_deinit();
            return err;
        }

#ifdef CONFIG_APP_WIFI_PROV_TRANSPORT_BLE
        app_wifi_print_qr(
            service_name,
            pop,
            PROV_TRANSPORT_BLE);
#else
        app_wifi_print_qr(
            service_name,
            pop,
            PROV_TRANSPORT_SOFTAP);
#endif

        intro_print(provisioned);

        ESP_LOGI(TAG,
                 "Provisioning started. Name: %s, POP: %s",
                 service_name,
                 pop);
    } else {
        ESP_LOGI(TAG,
                 "Already provisioned, starting Wi-Fi STA");

        intro_print(provisioned);

        /* Release provisioning resources; credentials already exist */
        network_prov_mgr_deinit();

        /* Connect using the saved Wi-Fi credentials */
        wifi_init_sta();
    }

    /* Wait until the device receives an IP address */
    xEventGroupWaitBits(
        wifi_event_group,
        WIFI_CONNECTED_EVENT,
        pdFALSE,
        pdTRUE,
        portMAX_DELAY);

    return ESP_OK;
}
