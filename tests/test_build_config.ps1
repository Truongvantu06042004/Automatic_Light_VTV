$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$checks = @(
    @{ Path = 'main/Kconfig.projbuild'; Pattern = '(?ms)^config SL_LED_COUNT\s+int "Number of WS2812 LEDs"\s+default 24\s+range 1 300'; Description = '24-LED default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_SL_LED_COUNT=24\r?$'; Description = '24-LED build default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_FREERTOS_TIMER_TASK_STACK_DEPTH=4096\r?$'; Description = '4-KiB timer stack build default' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_SL_LED_COUNT=24\r?$'; Description = '24-LED active config' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_FREERTOS_TIMER_TASK_STACK_DEPTH=4096\r?$'; Description = '4-KiB active timer stack' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_PM_LIGHT_SLEEP_CALLBACKS=y\r?$'; Description = 'light-sleep callbacks build default' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_PM_LIGHT_SLEEP_CALLBACKS=y\r?$'; Description = 'active light-sleep callbacks configuration' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_PM_PROFILING=y\r?$'; Description = 'PM lock profiling build default' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_PM_PROFILING=y\r?$'; Description = 'active PM lock profiling configuration' },
    @{ Path = 'main/CMakeLists.txt'; Pattern = '"app_pm\.c"'; Description = 'power-management monitor source' },
    @{ Path = 'main/include/app.h'; Pattern = '(?m)^esp_err_t app_pm_init\(void\);\r?$'; Description = 'power-management monitor interface' },
    @{ Path = 'main/app_input.c'; Pattern = 'GPIO_INTR_ANYEDGE'; Description = 'GPIO interrupt button configuration' },
    @{ Path = 'main/app_input.c'; Pattern = 'xQueueSendFromISR'; Description = 'GPIO ISR event queue' },
    @{ Path = 'main/app_input.c'; Pattern = '(?m)^#define POT_SAMPLE_PERIOD_MS\s+250\r?$'; Description = '250-ms manual potentiometer period' },
    @{ Path = 'main/app_input.c'; Pattern = '(?m)^#define LDR_SAMPLE_PERIOD_MS\s+500\r?$'; Description = '500-ms auto LDR period' },
    @{ Path = 'main/app_input.c'; Pattern = 'mode_value == SL_MANUAL'; Description = 'manual-only potentiometer sampling' },
    @{ Path = 'main/app_input.c'; Pattern = 'mode_value == SL_AUTO'; Description = 'auto-only LDR sampling' },
    @{ Path = 'main/app_control.c'; Pattern = '(?m)^#define CONTROL_IDLE_WAIT_MS\s+100\r?$'; Description = '100-ms control wait for automatic light sleep' },
    @{ Path = 'main/app_control.c'; Pattern = 'xQueueReceive\(queue, &e, pdMS_TO_TICKS\(CONTROL_IDLE_WAIT_MS\)\)'; Description = 'event-driven control wait' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_DIAG_METRICS_MAX_COUNT=8\r?$'; Description = 'compact Insights metrics capacity by default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_DIAG_VARIABLES_MAX_COUNT=8\r?$'; Description = 'compact Insights variable capacity by default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_HEAP_METRICS is not set\r?$'; Description = 'heap metrics disabled by default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_WIFI_METRICS is not set\r?$'; Description = 'Wi-Fi metrics disabled by default' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_NETWORK_VARIABLES is not set\r?$'; Description = 'network Variables disabled by default' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_DIAG_METRICS_MAX_COUNT=8\r?$'; Description = 'active compact Insights metrics capacity' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_DIAG_VARIABLES_MAX_COUNT=8\r?$'; Description = 'active compact Insights variable capacity' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_HEAP_METRICS is not set\r?$'; Description = 'active heap metrics disabled' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_WIFI_METRICS is not set\r?$'; Description = 'active Wi-Fi metrics disabled' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^# CONFIG_DIAG_ENABLE_NETWORK_VARIABLES is not set\r?$'; Description = 'active network Variables disabled' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_MBEDTLS_DYNAMIC_BUFFER=y\r?$'; Description = 'dynamic TLS buffers for HTTPS OTA' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_MBEDTLS_DYNAMIC_FREE_CONFIG_DATA=y\r?$'; Description = 'TLS configuration data released after setup' },
    @{ Path = 'sdkconfig.defaults'; Pattern = '(?m)^CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN=16384\r?$'; Description = '16 KB inbound TLS record buffer required by the OTA server' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_MBEDTLS_DYNAMIC_BUFFER=y\r?$'; Description = 'active dynamic TLS buffers for HTTPS OTA' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_MBEDTLS_DYNAMIC_FREE_CONFIG_DATA=y\r?$'; Description = 'active TLS configuration data release' },
    @{ Path = 'sdkconfig'; Pattern = '(?m)^CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN=16384\r?$'; Description = 'active 16 KB inbound TLS record buffer for HTTPS OTA' },
    @{ Path = 'CMakeLists.txt'; Pattern = 'set\(SL_OTA_DEMO_VERSION "1\.1\.6" CACHE STRING'; Description = 'selectable full OTA firmware version' },
    @{ Path = 'CMakeLists.txt'; Pattern = '1\.1\.6;1\.1\.7;1\.1\.8'; Description = 'three supported OTA firmware versions' },
    @{ Path = 'CMakeLists.txt'; Pattern = 'project\(smart_light_project VERSION "\$\{SL_OTA_DEMO_VERSION\}"\)'; Description = 'OTA image version embedded from selected variant' },
    @{ Path = 'main/app_feature_policy.c'; Pattern = '"1\.1\.7"'; Description = 'Brightness-removed OTA policy' },
    @{ Path = 'main/app_feature_policy.c'; Pattern = '"1\.1\.8"'; Description = 'colour-removed OTA policy' },
    @{ Path = 'main/app_cloud.c'; Pattern = 'if \(ota_features\.brightness\)'; Description = 'conditional Brightness RainMaker parameter' },
    @{ Path = 'main/app_cloud.c'; Pattern = 'if \(ota_features\.colour\)'; Description = 'conditional Hue/Saturation RainMaker parameters' },
    @{ Path = 'main/app_ota.c'; Pattern = 'RainMaker OTA: firmware written; rebooting into the new version'; Description = 'OTA success monitor log' },
    @{ Path = 'main/app_ota.c'; Pattern = 'esp_rmaker_local_ctrl_disable\(\)'; Description = 'Local Control stopped before RAM-intensive HTTPS OTA' },
    @{ Path = 'main/app_ota.c'; Pattern = 'esp_rmaker_local_ctrl_enable\(\)'; Description = 'Local Control restored after a failed OTA' },
    @{ Path = 'build_ota_variants.ps1'; Pattern = '& idf\.py -B \$buildDirectory -D "SL_OTA_DEMO_VERSION=\$version" reconfigure'; Description = 'per-version OTA reconfiguration' },
    @{ Path = 'build_ota_variants.ps1'; Pattern = 'function Assert-OtaTlsConfig'; Description = 'OTA build TLS configuration verification' },
    @{ Path = 'build_ota_variants.ps1'; Pattern = 'Assert-OtaTlsConfig \$buildDirectory'; Description = 'TLS configuration checked before each OTA binary is compiled' },
    @{ Path = 'build_ota_variants.ps1'; Pattern = '& ninja -C \$buildDirectory -j \$buildJobs all'; Description = 'bounded OTA build parallelism' },
    @{ Path = 'main/include/app.h'; Pattern = 'uint32_t app_pm_get_light_sleep_percent\(void\);'; Description = 'Light Sleep percentage interface' },
    @{ Path = 'main/app_pm.c'; Pattern = 'app_pm_get_light_sleep_percent\(void\)'; Description = 'Light Sleep percentage implementation' },
    @{ Path = 'main/app_pm.c'; Pattern = 'esp_pm_dump_locks\(stdout\)'; Description = 'PM lock diagnostic when light sleep is blocked' },
    @{ Path = 'main/app_pm.c'; Pattern = '(?m)^#define PM_MONITOR_STACK_SIZE\s+4096\s*$'; Description = '4-KiB PM monitor stack for PM lock diagnostics' },
    @{ Path = 'main/app_pm.c'; Pattern = 'xTaskCreate\(pm_monitor_task, "pm_monitor", PM_MONITOR_STACK_SIZE,'; Description = 'PM monitor uses the diagnostic-safe stack size' },
    @{ Path = 'main/app_display.c'; Pattern = 'LDR IDLE'; Description = 'Manual-mode OLED indicates that LDR is intentionally idle' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = '#include "esp_diagnostics_metrics.h"'; Description = 'Insights metrics API' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'esp_diag_metrics_register'; Description = 'custom Insights metric registration' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'esp_diag_metrics_add_uint'; Description = 'unsigned metric sampling' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_hue'; Description = 'hue Variable' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_power'; Description = 'light power Variable' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_brightness'; Description = 'brightness Variable' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_saturation'; Description = 'saturation Variable' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_mode'; Description = 'Manual/Auto mode Variable' },
    @{ Path = 'main/app_diagnostics.c'; Pattern = 'sl_sleep_pct'; Description = 'Light Sleep Variable and metric' }
)

foreach ($check in $checks) {
    $content = Get-Content -Raw (Join-Path $projectRoot $check.Path)
    if ($content -notmatch $check.Pattern) {
        throw "$($check.Path) is missing $($check.Description)."
    }
}

$diagnosticsSource = Get-Content -Raw (Join-Path $projectRoot 'main/app_diagnostics.c')
$variableCount = [regex]::Matches($diagnosticsSource, '(?m)^\s*\{"sl_(?!metric_)').Count
$metricCount = [regex]::Matches($diagnosticsSource, '(?m)^\s*\{"sl_metric_').Count
if ($variableCount -ne 6) {
    throw "Expected 6 compact Smart Light Insights Variables, found $variableCount."
}
if ($metricCount -ne 3) {
    throw "Expected 3 compact Smart Light Insights Metrics, found $metricCount."
}
foreach ($removedKey in @('sl_manual', 'sl_pot', 'sl_ambient', 'sl_ldr',
                           'sl_sensor', 'sl_schedule_enabled', 'sl_timer', 'sl_rtc',
                           'sl_wifi', 'sl_rssi', 'sl_storage', 'sl_control_ok',
                           'sl_ota_percent', 'sl_ota_status')) {
    if ($diagnosticsSource -match "`"$removedKey`"") {
        throw "Removed Insights key $removedKey is still registered."
    }
}

$activeConfig = Get-Content -Raw (Join-Path $projectRoot 'sdkconfig')
$rtcTotalMatch = [regex]::Match($activeConfig, '(?m)^CONFIG_RTC_STORE_DATA_SIZE=(\d+)\r?$')
$rtcCriticalMatch = [regex]::Match($activeConfig, '(?m)^CONFIG_RTC_STORE_CRITICAL_DATA_SIZE=(\d+)\r?$')
if (-not $rtcTotalMatch.Success -or -not $rtcCriticalMatch.Success) {
    throw 'Insights RTC data-store sizes are not configured.'
}
$nonCriticalBytes = [int]$rtcTotalMatch.Groups[1].Value - [int]$rtcCriticalMatch.Groups[1].Value
if ($nonCriticalBytes -lt 5000) {
    throw "Insights non-critical store is only $nonCriticalBytes bytes; it cannot retain two complete Smart Light samples."
}
if ($activeConfig -notmatch '(?m)^CONFIG_SL_DIAG_REPORT_SECONDS=5\r?$') {
    throw 'Insights samples are not configured every five seconds for the live demo.'
}
if ($activeConfig -notmatch '(?m)^CONFIG_ESP_INSIGHTS_CLOUD_POST_MIN_INTERVAL_SEC=5\r?$' -or
    $activeConfig -notmatch '(?m)^CONFIG_ESP_INSIGHTS_CLOUD_POST_MAX_INTERVAL_SEC=5\r?$') {
    throw 'Insights cloud posts are not locked to the five-second live-demo interval.'
}
if ($diagnosticsSource -notmatch 'esp_insights_send_data\(\)') {
    throw 'The first complete Smart Light sample is not explicitly queued for cloud delivery.'
}
$cloudSource = Get-Content -Raw (Join-Path $projectRoot 'main/app_cloud.c')
if ($cloudSource -notmatch 'diagnostics\s*&&\s*\(last_diag\s*==\s*0\s*\|\|') {
    throw 'The first complete Smart Light sample is delayed instead of being sent as soon as Insights is ready.'
}

Write-Output 'PASS: 24-LED, power management and 6-Variable Smart Light Insights telemetry are configured.'
