#include "app_model.h"
#include "app_remote.h"
#include "app_button_policy.h"
#include "app_feature_policy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool sl_cloud_report_due(bool just_connected, uint32_t now_tick, uint32_t last_report_tick,
                         uint32_t periodic_interval_ticks, uint32_t change_interval_ticks,
                         uint32_t reported_revision, uint32_t current_revision);
int sl_cloud_brightness_value(const sl_model_t *model);
const char *sl_cloud_mode_text(const sl_model_t *model);
const char *sl_cloud_power_text(const sl_model_t *model);

static int checks;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        checks++;                                                                                            \
        if (!(x)) {                                                                                          \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                                             \
            exit(1);                                                                                         \
        }                                                                                                    \
    } while (0)
static const int64_t E = 1704067200LL;
static void send(sl_model_t *m, sl_event_type_t type, int value, int extra, int64_t now)
{
    sl_model_event(m, (sl_event_t){.type = type, .value = value, .extra = extra}, now);
}
static void pickup(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    CHECK(!m.settings.power && m.settings.mode == SL_MANUAL);
    send(&m, SL_POT, 30, 0, 0);
    CHECK(m.settings.manual_brightness == 40 && !m.pot_captured);
    send(&m, SL_BRIGHTNESS, 80, 0, 0);
    send(&m, SL_POT, 30, 0, 0);
    CHECK(m.settings.manual_brightness == 80 && !m.pot_captured);
    send(&m, SL_POT, 60, 0, 0);
    CHECK(m.settings.manual_brightness == 80);
    send(&m, SL_POT, 82, 0, 0);
    CHECK(m.pot_captured && m.settings.manual_brightness == 82);
    send(&m, SL_POT, 70, 0, 0);
    CHECK(m.settings.manual_brightness == 70);
    send(&m, SL_BRIGHTNESS, 20, 0, 0);
    CHECK(!m.pot_captured);
    send(&m, SL_POT, 60, 0, 0);
    CHECK(m.settings.manual_brightness == 20);
    send(&m, SL_POT, 10, 0, 0);
    CHECK(m.pot_captured && m.settings.manual_brightness == 10);
    send(&m, SL_MODE, SL_AUTO, 0, 0);
    send(&m, SL_POT, 90, 0, 0);
    CHECK(m.settings.mode == SL_AUTO && m.settings.manual_brightness == 10 && !m.pot_captured);
    send(&m, SL_MODE, SL_MANUAL, 0, 0);
    send(&m, SL_POT, 80, 0, 0);
    CHECK(m.settings.manual_brightness == 10 && !m.pot_captured);
}
static void auto_power(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    send(&m, SL_MODE, SL_AUTO, 0, 0);
    send(&m, SL_POWER, 1, 0, 0);
    send(&m, SL_SENSOR, 3000, 10, 0);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 90);
    send(&m, SL_POWER, 0, 0, 0);
    send(&m, SL_SENSOR, 3500, 0, 0);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 0 && m.settings.mode == SL_AUTO);
    send(&m, SL_POWER, 1, 0, 0);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 100);
    send(&m, SL_COLOR, 240, 80, 0);
    CHECK(m.settings.mode == SL_AUTO && m.settings.hue == 240);
    send(&m, SL_SENSOR, -1, 45, 0);
    sl_model_output(&m, 2000000);
    CHECK(!m.sensor_valid && m.output_brightness == 45);
    send(&m, SL_BRIGHTNESS, 35, 0, 0);
    CHECK(m.settings.mode == SL_MANUAL && !m.pot_captured);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 35);
    send(&m, SL_POWER, 0, 0, 0);
    send(&m, SL_BRIGHTNESS, 60, 0, 0);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 0 && !m.settings.power && m.settings.manual_brightness == 60);
}
static void countdown(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    sl_model_tick(&m, 0, E);
    send(&m, SL_POWER, 1, 0, 0);
    send(&m, SL_TIMER, 60, 0, 0);
    CHECK(m.timer_active && m.settings.timer_end_epoch == E + 60);
    CHECK(sl_model_remaining(&m, 10000000) == 50);
    send(&m, SL_MODE, SL_AUTO, 0, 10000000);
    CHECK(m.timer_active);
    sl_model_tick(&m, 10000000, E + 3610); /* Clock jumps forward one hour. */
    CHECK(sl_model_remaining(&m, 10000000) == 50 && m.settings.timer_end_epoch == E + 3660);
    sl_model_tick(&m, 20000000, E + 20); /* Clock jumps backward. */
    CHECK(sl_model_remaining(&m, 20000000) == 40 && m.settings.timer_end_epoch == E + 60);
    sl_model_tick(&m, 60000000, E + 60);
    sl_model_output(&m, 100000);
    CHECK(!m.timer_active && !m.settings.power && m.output_brightness == 0 && m.settings.mode == SL_AUTO);
    send(&m, SL_SENSOR, 3500, 0, 60000000);
    sl_model_output(&m, 2000000);
    CHECK(m.output_brightness == 0);
    send(&m, SL_POWER, 1, 0, 61000000);
    send(&m, SL_TIMER, 30, 0, 61000000);
    send(&m, SL_POWER, 0, 0, 62000000);
    CHECK(!m.timer_active && m.settings.timer_end_epoch == 0);
    send(&m, SL_TIMER, 30, 0, 62000000);
    send(&m, SL_TIMER_CANCEL, 0, 0, 62000000);
    CHECK(!m.timer_active);
    send(&m, SL_TIMER, 10, 0, 0);
    send(&m, SL_TIMER, 20, 0, 5000000);
    CHECK(sl_model_remaining(&m, 5000000) == 20);
}
static void restore(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    sl_model_tick(&m, 0, E);
    send(&m, SL_POWER, 1, 0, 0);
    send(&m, SL_TIMER, 120, 0, 0);
    sl_settings_t saved = m.settings;
    sl_model_init(&m, &saved);
    CHECK(m.timer_waiting_clock);
    sl_model_tick(&m, 1000000, E + 30);
    CHECK(!m.timer_waiting_clock && sl_model_remaining(&m, 1000000) == 90);
    sl_model_init(&m, &saved);
    sl_model_tick(&m, 1000000, E + 180);
    CHECK(!m.timer_active && !m.settings.power && m.settings.timer_end_epoch == 0);
    sl_model_init(&m, &saved);
    sl_model_tick(&m, 1000000, 0);
    sl_model_output(&m, 2000000);
    CHECK(m.timer_waiting_clock && m.output_brightness == 0);
    send(&m, SL_TIMER_CANCEL, 0, 0, 1000000);
    sl_model_output(&m, 2000000);
    CHECK(!m.timer_waiting_clock && m.output_brightness == 40);
    sl_model_init(&m, NULL);
    send(&m, SL_TIMER, 60, 0, 0);
    CHECK(m.settings.timer_end_epoch == 0);
    sl_model_tick(&m, 10000000, E);
    CHECK(m.settings.timer_end_epoch == E + 50);
}
static void schedules(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    sl_event_t schedule = {.type = SL_SCHEDULE, .value = 421, .extra = 422, .epoch = 1};
    sl_model_tick(&m, 0, E + 50);
    sl_model_event(&m, schedule, 0);
    sl_model_tick(&m, 10000000, E + 60);
    CHECK(m.settings.power);
    send(&m, SL_POWER, 0, 0, 11000000);
    sl_model_tick(&m, 12000000, E + 62);
    CHECK(!m.settings.power);
    send(&m, SL_POWER, 1, 0, 20000000);
    send(&m, SL_TIMER, 300, 0, 20000000);
    sl_model_tick(&m, 70000000, E + 120);
    CHECK(!m.settings.power && !m.timer_active);
    sl_model_init(&m, NULL);
    sl_model_event(&m, schedule, 0);
    sl_model_tick(&m, 0, E + 60);
    CHECK(!m.settings.power); /* Never replay on boot. */
    sl_model_init(&m, NULL);
    sl_model_tick(&m, 0, E);
    sl_model_event(&m, schedule, 0);
    sl_model_tick(&m, 1000000, E + 60);
    CHECK(!m.settings.power); /* One-minute clock correction. */
    sl_model_tick(&m, 1000000, E + 86460);
    CHECK(!m.settings.power); /* No replay after clock jump. */
    sl_model_tick(&m, 2000000, E + 172850);
    sl_model_tick(&m, 12000000, E + 172860);
    CHECK(m.settings.power); /* Next normal daily transition. */
    sl_model_init(&m, NULL);
    sl_model_tick(&m, 0, E + 50);
    sl_model_event(&m, schedule, 0);
    send(&m, SL_TIMER, 10, 0, 0);
    sl_model_tick(&m, 10000000, E + 60);
    CHECK(!m.settings.power && !m.timer_active); /* Expiry beats schedule ON. */
}
static void cloud_schedule_reporting(void)
{
    /* A schedule must not leave the phone showing the old Power state for the
     * whole periodic cloud-report interval. */
    CHECK(sl_cloud_report_due(false, 0, 0, 60000, 1000, 0, 0));
    CHECK(!sl_cloud_report_due(false, 500, 100, 60000, 1000, 7, 7));
    CHECK(!sl_cloud_report_due(false, 900, 100, 60000, 1000, 7, 8));
    CHECK(sl_cloud_report_due(false, 1100, 100, 60000, 1000, 7, 8));
    CHECK(sl_cloud_report_due(false, 60100, 100, 60000, 1000, 7, 7));
    CHECK(sl_cloud_report_due(true, 500, 100, 60000, 1000, 7, 7));
    /* Unsigned tick arithmetic must also work across the FreeRTOS tick wrap. */
    CHECK(sl_cloud_report_due(false, 0x00000300u, 0xffffff00u, 60000, 1000, 7, 8));
}
static void cloud_display_sync(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);

    m.settings.manual_brightness = 73;
    m.output_brightness = 0;
    m.settings.power = false;
    CHECK(sl_cloud_brightness_value(&m) == 73);
    CHECK(!strcmp(sl_cloud_mode_text(&m), "MANUAL"));
    CHECK(!strcmp(sl_cloud_power_text(&m), "OFF"));

    m.settings.mode = SL_AUTO;
    m.output_brightness = 46;
    m.settings.power = true;
    CHECK(sl_cloud_brightness_value(&m) == 46);
    CHECK(!strcmp(sl_cloud_mode_text(&m), "AUTO"));
    CHECK(!strcmp(sl_cloud_power_text(&m), "ON"));
}
static void button_gestures(void)
{
    sl_button_policy_t policy;
    sl_event_t event;

    sl_button_policy_init(&policy);
    CHECK(sl_button_policy_release(&policy, 1000) == SL_BUTTON_TOGGLE_MODE);
    CHECK(sl_button_policy_expire(&policy, 1350) == SL_BUTTON_NONE);
    CHECK(!policy.pending);

    sl_button_policy_init(&policy);
    CHECK(sl_button_policy_release(&policy, 1000) == SL_BUTTON_TOGGLE_MODE);
    CHECK(sl_button_policy_release(&policy, 1350) == SL_BUTTON_TOGGLE_MODE);
    CHECK(sl_button_policy_expire(&policy, 2000) == SL_BUTTON_NONE);

    /* Every short GPIO9 release is a mode command, never a power command. */
    sl_button_policy_init(&policy);
    CHECK(sl_button_policy_release(&policy, 1000) == SL_BUTTON_TOGGLE_MODE);
    CHECK(sl_button_policy_release(&policy, 1351) == SL_BUTTON_TOGGLE_MODE);
    CHECK(sl_button_policy_expire(&policy, 1701) == SL_BUTTON_NONE);

    /* Cancelling a hold must not leave a delayed short-press command. */
    sl_button_policy_init(&policy);
    CHECK(sl_button_policy_release(&policy, 1000) == SL_BUTTON_TOGGLE_MODE);
    sl_button_policy_cancel(&policy);
    CHECK(sl_button_policy_expire(&policy, 10000) == SL_BUTTON_NONE);

    CHECK(sl_button_gesture_to_event(SL_BUTTON_TOGGLE_POWER, &event));
    CHECK(event.type == SL_TOGGLE_POWER);
    CHECK(sl_button_gesture_to_event(SL_BUTTON_TOGGLE_MODE, &event));
    CHECK(event.type == SL_TOGGLE_MODE);
    CHECK(!sl_button_gesture_to_event(SL_BUTTON_NONE, &event));
}
static void ota_feature_versions(void)
{
    sl_ota_features_t features;

    CHECK(sl_ota_features_for_version("1.1.6", &features));
    CHECK(features.brightness && features.colour);

    CHECK(sl_ota_features_for_version("1.1.7", &features));
    CHECK(!features.brightness && features.colour);

    CHECK(sl_ota_features_for_version("1.1.8", &features));
    CHECK(features.brightness && !features.colour);

    CHECK(!sl_ota_features_for_version("9.9.9", &features));
    CHECK(!sl_ota_features_for_version(NULL, &features));
    CHECK(!sl_ota_features_for_version("1.1.6", NULL));
}
static void persistence_and_bounds(void)
{
    sl_model_t m;
    sl_model_init(&m, NULL);
    sl_model_tick(&m, 0, E);
    sl_settings_t before = m.settings;
    CHECK(!sl_model_event(&m, (sl_event_t){.type = SL_SENSOR, .value = 3500, .extra = 0}, 0));
    CHECK(!memcmp(&before, &m.settings, sizeof(before)));
    send(&m, SL_BRIGHTNESS, 1000, 0, 0);
    CHECK(m.settings.manual_brightness == 100);
    send(&m, SL_COLOR, -10, 200, 0);
    CHECK(m.settings.hue == 0 && m.settings.saturation == 100);
    send(&m, SL_TIMER, 0, 0, 0);
    CHECK(!m.timer_active);
    send(&m, SL_TIMER, 604801, 0, 0);
    CHECK(!m.timer_active);
    /* Random event sequences exercise output bounds and power priority. */
    srand(32);
    for (int i = 0; i < 10000; i++) {
        int kind = rand() % 8;
        const sl_event_type_t types[] = {SL_POWER, SL_MODE,   SL_BRIGHTNESS, SL_COLOR,
                                         SL_POT,   SL_SENSOR, SL_TIMER,      SL_TIMER_CANCEL};
        send(&m, types[kind], rand() % 102, rand() % 101, (int64_t)i * 100000);
        sl_model_tick(&m, (int64_t)i * 100000, E + i / 10);
        sl_model_output(&m, 100000);
        CHECK(m.output_brightness >= 0 && m.output_brightness <= 100);
        CHECK(m.settings.power || m.output_brightness == 0);
        CHECK(m.settings.manual_brightness >= 0 && m.settings.manual_brightness <= 100);
    }
}
static void rainmaker_commands(void)
{
    sl_event_t e;
    sl_model_t m;
    sl_model_init(&m, NULL);
    CHECK(sl_remote_decode("Auto Mode", SL_REMOTE_BOOL, 1, NULL, &e));
    sl_model_event(&m, e, 0);
    CHECK(m.settings.mode == SL_AUTO);
    CHECK(sl_remote_decode("Brightness", SL_REMOTE_INT, 75, NULL, &e));
    sl_model_event(&m, e, 0);
    CHECK(m.settings.mode == SL_MANUAL && m.settings.manual_brightness == 75);
    CHECK(sl_remote_decode("Hue", SL_REMOTE_INT, 240, NULL, &e));
    sl_model_event(&m, e, 0);
    CHECK(sl_remote_decode("Saturation", SL_REMOTE_INT, 80, NULL, &e));
    sl_model_event(&m, e, 0);
    CHECK(m.settings.hue == 240 && m.settings.saturation == 80);
    CHECK(!sl_remote_decode("Brightness", SL_REMOTE_INT, 101, NULL, &e));
    CHECK(!sl_remote_decode("Power", SL_REMOTE_STRING, 0, "true", &e));
    CHECK(!sl_remote_decode("Actual Brightness", SL_REMOTE_INT, 10, NULL, &e));
    CHECK(sl_remote_decode("Countdown Seconds", SL_REMOTE_INT, 60, NULL, &e) && e.type == SL_TIMER);
    CHECK(sl_remote_decode("Countdown Seconds", SL_REMOTE_INT, 0, NULL, &e) && e.type == SL_TIMER_CANCEL);
    CHECK(!sl_remote_decode("Countdown Seconds", SL_REMOTE_INT, 604801, NULL, &e));
    CHECK(sl_remote_decode("On Time", SL_REMOTE_STRING, 0, "18:30", &e));
    sl_model_event(&m, e, 0);
    CHECK(sl_remote_decode("Off Time", SL_REMOTE_STRING, 0, "23:45", &e));
    sl_model_event(&m, e, 0);
    CHECK(m.settings.on_minute == 1110 && m.settings.off_minute == 1425);
    CHECK(!sl_remote_decode("On Time", SL_REMOTE_STRING, 0, "24:00", &e));
    CHECK(!sl_remote_decode("Off Time", SL_REMOTE_STRING, 0, "1:30", &e));
    CHECK(sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2024-01-01 07:00:00", &e));
    CHECK(e.type == SL_CLOCK_SET && e.epoch == 1704067200LL);
    CHECK(sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2024-02-29 12:00:00", &e));
    CHECK(!sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2025-02-29 12:00:00", &e));
    CHECK(!sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2026-04-31 12:00:00", &e));
    CHECK(!sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2026-12-03 25:00:00", &e));
    CHECK(!sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, "2026-12-03 12:00:00extra", &e));
    CHECK(!sl_remote_decode("Set Time", SL_REMOTE_STRING, 0, NULL, &e));
}
int main(void)
{
    rainmaker_commands();
    pickup();
    auto_power();
    countdown();
    restore();
    schedules();
    cloud_schedule_reporting();
    cloud_display_sync();
    button_gestures();
    ota_feature_versions();
    persistence_and_bounds();
    printf(
        "PASS: %d checks across pickup, auto/power, timers, RTC restore, schedules and randomized events\n",
        checks);
    return 0;
}
