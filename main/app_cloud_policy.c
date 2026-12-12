#include "app_cloud_policy.h"

#include <stddef.h>

bool sl_cloud_report_due(bool just_connected, uint32_t now_tick, uint32_t last_report_tick,
                         uint32_t periodic_interval_ticks, uint32_t change_interval_ticks,
                         uint32_t reported_revision, uint32_t current_revision)
{
    if (just_connected || last_report_tick == 0)
        return true;

    uint32_t elapsed = now_tick - last_report_tick;
    if (elapsed >= periodic_interval_ticks)
        return true;

    return current_revision != reported_revision && elapsed >= change_interval_ticks;
}

int sl_cloud_brightness_value(const sl_model_t *model)
{
    if (model == NULL)
        return 0;
    return model->settings.mode == SL_MANUAL ? model->settings.manual_brightness
                                             : model->output_brightness;
}

const char *sl_cloud_mode_text(const sl_model_t *model)
{
    return model && model->settings.mode == SL_AUTO ? "AUTO" : "MANUAL";
}

const char *sl_cloud_power_text(const sl_model_t *model)
{
    return model && model->settings.power ? "ON" : "OFF";
}
