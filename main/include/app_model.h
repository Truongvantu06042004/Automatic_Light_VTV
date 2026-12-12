#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { SL_MANUAL, SL_AUTO } sl_mode_t;
typedef enum {
    SL_POWER,
    SL_TOGGLE_POWER,
    SL_MODE,
    SL_TOGGLE_MODE,
    SL_BRIGHTNESS,
    SL_COLOR,
    SL_POT,
    SL_SENSOR,
    SL_TIMER,
    SL_TIMER_CANCEL,
    SL_SCHEDULE,
    SL_CLOCK_SET,
    SL_HUE,
    SL_SATURATION,
    SL_SCHEDULE_ON,
    SL_SCHEDULE_OFF,
    SL_SCHEDULE_ENABLE
} sl_event_type_t;
typedef struct {
    sl_event_type_t type;
    int value, extra;
    int64_t epoch;
} sl_event_t;

/* Only this structure is persisted. Measured values never trigger flash writes. */
typedef struct {
    uint32_t version;
    int mode, manual_brightness, hue, saturation;
    bool power;
    bool schedule_enabled;
    int on_minute, off_minute;
    int64_t timer_end_epoch;
} sl_settings_t;
typedef struct {
    sl_settings_t settings;
    int output_brightness, auto_brightness;
    int pot_percent, ldr_raw, ambient_percent;
    bool pot_seen, pot_captured, sensor_valid;
    bool timer_active, timer_waiting_clock;
    int64_t timer_deadline_us;
    int64_t schedule_last_minute;
    int64_t last_tick_us;
    bool clock_valid;
    int64_t epoch;
} sl_model_t;

void sl_model_init(sl_model_t *m, const sl_settings_t *saved);
bool sl_model_event(sl_model_t *m, sl_event_t e, int64_t now_us);
bool sl_model_tick(sl_model_t *m, int64_t now_us, int64_t epoch);
int sl_model_remaining(const sl_model_t *m, int64_t now_us);
void sl_model_output(sl_model_t *m, int64_t elapsed_us);
