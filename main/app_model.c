/* Application policy, independent of ESP-IDF, shared by firmware and host tests. */
#include "app_model.h"
#include <stdlib.h>
#include <string.h>

#define VALID_EPOCH 1704067200LL
static int clamp(int x, int lo, int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}
static void release_pot(sl_model_t *m)
{
    m->pot_captured = false;
}

void sl_model_init(sl_model_t *m, const sl_settings_t *saved)
{
    memset(m, 0, sizeof(*m));
    m->settings = (sl_settings_t){
        .version = 1, .manual_brightness = 40, .saturation = 0, .on_minute = 18 * 60, .off_minute = 23 * 60};
    if (saved && saved->version == 1)
        m->settings = *saved;
    sl_settings_t *s = &m->settings;
    s->mode = s->mode == SL_AUTO ? SL_AUTO : SL_MANUAL;
    s->manual_brightness = clamp(s->manual_brightness, 0, 100);
    s->hue = clamp(s->hue, 0, 360);
    s->saturation = clamp(s->saturation, 0, 100);
    s->on_minute = clamp(s->on_minute, 0, 1439);
    s->off_minute = clamp(s->off_minute, 0, 1439);
    m->auto_brightness = 50;
    m->ldr_raw = -1;
    m->schedule_last_minute = -1;
    m->timer_active = s->timer_end_epoch > 0;
    m->timer_waiting_clock = m->timer_active;
}

bool sl_model_event(sl_model_t *m, sl_event_t e, int64_t now)
{
    sl_settings_t before = m->settings;
    sl_settings_t *s = &m->settings;
    switch (e.type) {
    case SL_POWER:
    case SL_TOGGLE_POWER:
        s->power = e.type == SL_POWER ? !!e.value : !s->power;
        if (!s->power) {
            m->timer_active = false;
            m->timer_waiting_clock = false;
            s->timer_end_epoch = 0;
        }
        break;
    case SL_MODE:
    case SL_TOGGLE_MODE:
        s->mode = e.type == SL_MODE ? (e.value == SL_AUTO ? SL_AUTO : SL_MANUAL) : !s->mode;
        release_pot(m);
        break;
    case SL_BRIGHTNESS:
        s->mode = SL_MANUAL;
        s->manual_brightness = clamp(e.value, 0, 100);
        release_pot(m);
        break;
    case SL_COLOR:
        s->hue = clamp(e.value, 0, 360);
        s->saturation = clamp(e.extra, 0, 100);
        break;
    case SL_HUE:
        s->hue = clamp(e.value, 0, 360);
        break;
    case SL_SATURATION:
        s->saturation = clamp(e.value, 0, 100);
        break;
    case SL_POT: {
        int old = m->pot_percent, v = clamp(e.value, 0, 100);
        bool seen = m->pot_seen;
        m->pot_seen = true;
        m->pot_percent = v;
        if (s->mode != SL_MANUAL) {
            release_pot(m);
            break;
        }
        int target = s->manual_brightness;
        if (abs(v - target) <= 3 ||
            (seen && ((old < target && v >= target) || (old > target && v <= target))))
            m->pot_captured = true;
        if (m->pot_captured && abs(v - target) >= 2)
            s->manual_brightness = v;
        break;
    }
    case SL_SENSOR:
        m->ldr_raw = e.value;
        m->sensor_valid = e.value >= 0;
        if (m->sensor_valid) {
            m->ambient_percent = clamp(e.extra, 0, 100);
            int target = 100 - m->ambient_percent;
            if (abs(target - m->auto_brightness) >= 3)
                m->auto_brightness = target;
        } else
            m->auto_brightness = clamp(e.extra, 0, 100);
        break;
    case SL_TIMER:
        if (e.value > 0 && e.value <= 604800) {
            m->timer_active = true;
            m->timer_waiting_clock = false;
            m->timer_deadline_us = now + (int64_t)e.value * 1000000;
            s->timer_end_epoch = m->clock_valid ? m->epoch + e.value : 0;
        }
        break;
    case SL_TIMER_CANCEL:
        m->timer_active = false;
        m->timer_waiting_clock = false;
        s->timer_end_epoch = 0;
        break;
    case SL_SCHEDULE:
        s->schedule_enabled = !!e.epoch;
        s->on_minute = clamp(e.value, 0, 1439);
        s->off_minute = clamp(e.extra, 0, 1439);
        /* An edited schedule starts at the next minute, not immediately. */
        m->schedule_last_minute = m->clock_valid ? m->epoch / 60 : -1;
        break;
    case SL_SCHEDULE_ON:
    case SL_SCHEDULE_OFF:
    case SL_SCHEDULE_ENABLE:
        if (e.type == SL_SCHEDULE_ON)
            s->on_minute = clamp(e.value, 0, 1439);
        else if (e.type == SL_SCHEDULE_OFF)
            s->off_minute = clamp(e.value, 0, 1439);
        else
            s->schedule_enabled = !!e.value;
        m->schedule_last_minute = m->clock_valid ? m->epoch / 60 : -1;
        break;
    default:
        break;
    }
    return memcmp(&before, s, sizeof(before)) != 0;
}

bool sl_model_tick(sl_model_t *m, int64_t now, int64_t epoch)
{
    sl_settings_t before = m->settings;
    bool clock_jump = m->clock_valid && epoch >= VALID_EPOCH &&
                      llabs((epoch - m->epoch) - (now - m->last_tick_us) / 1000000) > 2;
    m->epoch = epoch;
    m->clock_valid = epoch >= VALID_EPOCH;
    m->last_tick_us = now;
    if (m->timer_active && m->clock_valid) {
        if (m->timer_waiting_clock) {
            int64_t left = m->settings.timer_end_epoch - epoch;
            m->timer_deadline_us = now + (left > 0 ? left : 0) * 1000000;
            m->timer_waiting_clock = false;
        } else {
            /* Rebase persisted wall-clock end after a clock correction. */
            int64_t end = epoch + sl_model_remaining(m, now);
            if (llabs(end - m->settings.timer_end_epoch) > 2)
                m->settings.timer_end_epoch = end;
        }
    }
    if (m->clock_valid) {
        int64_t minute = epoch / 60;
        if (m->schedule_last_minute >= 0 && minute > m->schedule_last_minute &&
            minute - m->schedule_last_minute <= 2 && !clock_jump && m->settings.schedule_enabled) {
            int local = (int)((minute + 7 * 60) % 1440); /* UTC+7 Vietnam */
            if (local == m->settings.on_minute)
                m->settings.power = true;
            if (local == m->settings.off_minute) {
                m->settings.power = false;
                m->timer_active = false;
                m->timer_waiting_clock = false;
                m->settings.timer_end_epoch = 0;
            }
        }
        m->schedule_last_minute = minute;
    }
    /* Expiry wins over a schedule ON in the same iteration. */
    if (m->timer_active && !m->timer_waiting_clock && now >= m->timer_deadline_us) {
        m->timer_active = false;
        m->settings.timer_end_epoch = 0;
        m->settings.power = false;
    }
    return memcmp(&before, &m->settings, sizeof(before)) != 0;
}

int sl_model_remaining(const sl_model_t *m, int64_t now)
{
    if (!m->timer_active || m->timer_waiting_clock)
        return 0;
    int64_t left = m->timer_deadline_us - now;
    return left > 0 ? (int)((left + 999999) / 1000000) : 0;
}

void sl_model_output(sl_model_t *m, int64_t elapsed)
{
    int target = !m->settings.power || m->timer_waiting_clock ? 0
                 : m->settings.mode == SL_AUTO                ? m->auto_brightness
                                                              : m->settings.manual_brightness;
    if (!m->settings.power || m->timer_waiting_clock) {
        m->output_brightness = 0;
        return;
    }
    int step = (int)(elapsed / 20000); /* 50 percentage points/second */
    if (step < 1)
        step = 1;
    if (step > 100)
        step = 100;
    int d = target - m->output_brightness;
    m->output_brightness += clamp(d, -step, step);
}
