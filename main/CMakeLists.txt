idf_component_register(
    SRCS "app_main.c" "app_model.c" "app_feature_policy.c" "app_control.c" "app_light.c"
         "app_input.c" "app_button_policy.c" "app_clock.c" "app_display.c" "app_cloud.c" "app_cloud_policy.c" "app_remote.c"
         "app_diagnostics.c" "app_ota.c" "app_pm.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash esp_wifi esp_event esp_netif app_update
             esp_timer esp_adc driver esp_app_format led_strip lwip app_wifi
             esp_rainmaker esp_insights esp_diagnostics esp_https_ota esp_http_client esp_pm)
