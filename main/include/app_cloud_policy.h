#pragma once

#include "app_model.h"
#include <stdbool.h>
#include <stdint.h>

/* Decide when the phone/cloud should receive an updated state snapshot.
 * Tick subtraction is deliberately unsigned so FreeRTOS tick wrap is safe. */
bool sl_cloud_report_due(bool just_connected, uint32_t now_tick, uint32_t last_report_tick,
                         uint32_t periodic_interval_ticks, uint32_t change_interval_ticks,
                         uint32_t reported_revision, uint32_t current_revision);

/* Values displayed by both RainMaker and ESP Insights. */
int sl_cloud_brightness_value(const sl_model_t *model);
const char *sl_cloud_mode_text(const sl_model_t *model);
const char *sl_cloud_power_text(const sl_model_t *model);
