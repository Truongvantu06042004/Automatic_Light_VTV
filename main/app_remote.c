#include "app_remote.h"
#include <string.h>
static int digits(const char *p, int n)
{
    int v = 0;
    for (int i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9')
            return -1;
        v = v * 10 + p[i] - '0';
    }
    return v;
}
static bool minute(const char *s, int *out)
{
    if (!s || strlen(s) != 5 || s[2] != ':')
        return false;
    int h = digits(s, 2), m = digits(s + 3, 2);
    if (h < 0 || h > 23 || m < 0 || m > 59)
        return false;
    *out = h * 60 + m;
    return true;
}
static bool leap(int y)
{
    return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
}
static bool local_epoch(const char *s, int64_t *out)
{
    if (!s || strlen(s) != 19 || s[4] != '-' || s[7] != '-' || s[10] != ' ' || s[13] != ':' || s[16] != ':')
        return false;
    int y = digits(s, 4), m = digits(s + 5, 2), d = digits(s + 8, 2), h = digits(s + 11, 2),
        n = digits(s + 14, 2), sec = digits(s + 17, 2);
    static const int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (y < 2024 || y > 2099 || m < 1 || m > 12 || d < 1 || d > month_days[m - 1] + (m == 2 && leap(y)) ||
        h < 0 || h > 23 || n < 0 || n > 59 || sec < 0 || sec > 59)
        return false;
    int64_t days = 0;
    for (int year = 1970; year < y; year++)
        days += 365 + leap(year);
    for (int month = 1; month < m; month++)
        days += month_days[month - 1] + (month == 2 && leap(y));
    *out = (days + d - 1) * 86400 + h * 3600 + n * 60 + sec - 7 * 3600;
    return *out >= 1704067200LL && *out <= 4102444799LL;
}
bool sl_remote_decode(const char *name, sl_remote_type_t type, int v, const char *text, sl_event_t *out)
{
    if (!name || !out)
        return false;
    sl_event_t e = {0};
    bool valid = false;
    if (type == SL_REMOTE_BOOL && (v == 0 || v == 1)) {
        valid = true;
        e.value = v;
        if (!strcmp(name, "Power"))
            e.type = SL_POWER;
        else if (!strcmp(name, "Auto Mode"))
            e.type = SL_MODE;
        else if (!strcmp(name, "Daily Schedule"))
            e.type = SL_SCHEDULE_ENABLE;
        else
            valid = false;
    } else if (type == SL_REMOTE_INT) {
        e.value = v;
        valid = true;
        if (!strcmp(name, "Brightness")) {
            e.type = SL_BRIGHTNESS;
            valid = v >= 0 && v <= 100;
        } else if (!strcmp(name, "Hue")) {
            e.type = SL_HUE;
            valid = v >= 0 && v <= 360;
        } else if (!strcmp(name, "Saturation")) {
            e.type = SL_SATURATION;
            valid = v >= 0 && v <= 100;
        } else if (!strcmp(name, "Countdown Seconds")) {
            e.type = v ? SL_TIMER : SL_TIMER_CANCEL;
            valid = v >= 0 && v <= 604800;
        } else
            valid = false;
    } else if (type == SL_REMOTE_STRING) {
        if (!strcmp(name, "On Time")) {
            e.type = SL_SCHEDULE_ON;
            valid = minute(text, &e.value);
        } else if (!strcmp(name, "Off Time")) {
            e.type = SL_SCHEDULE_OFF;
            valid = minute(text, &e.value);
        } else if (!strcmp(name, "Set Time")) {
            e.type = SL_CLOCK_SET;
            valid = local_epoch(text, &e.epoch);
        }
    }
    if (valid)
        *out = e;
    return valid;
}
