/* display_format.c — pure formatting for the LED matrix fields (T017, T029). */

#include "display_format.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PLACEHOLDER_DATE     "--.--.----"
#define PLACEHOLDER_WEEKDAY  "--"
#define PLACEHOLDER_TIME_HM  "--:--"
#define PLACEHOLDER_TIME_SEC ":--"
#define PLACEHOLDER_TEMP     "--\xC2\xB0"
#define DEGREE_UTF8          "\xC2\xB0"

/* Indexed by tm_wday (0 = Sunday): ВС ПН ВТ СР ЧТ ПТ СБ */
static const char *const WEEKDAYS[7] = {
    "\xD0\x92\xD0\xA1", "\xD0\x9F\xD0\x9D", "\xD0\x92\xD0\xA2", "\xD0\xA1\xD0\xA0",
    "\xD0\xA7\xD0\xA2", "\xD0\x9F\xD0\xA2", "\xD0\xA1\xD0\x91",
};

/* First two characters of the 9 icon families, in table order */
static const char *const ICON_FAMILIES[9] = {
    "01", "02", "03", "04", "09", "10", "11", "13", "50",
};

static void put(char *buf, size_t len, const char *text)
{
    if (buf == NULL || len == 0) {
        return;
    }
    snprintf(buf, len, "%s", text);
}

void display_format_date(const struct tm *tm, bool valid, char *buf, size_t len)
{
    if (buf == NULL || len == 0) {
        return;
    }
    if (!valid || tm == NULL || tm->tm_mday < 1 || tm->tm_mday > 31 ||
        tm->tm_mon < 0 || tm->tm_mon > 11 || tm->tm_year + 1900 < 1000 ||
        tm->tm_year + 1900 > 9999) {
        put(buf, len, PLACEHOLDER_DATE);
        return;
    }
    snprintf(buf, len, "%02d.%02d.%04d", tm->tm_mday, tm->tm_mon + 1, tm->tm_year + 1900);
}

void display_format_weekday(const struct tm *tm, bool valid, char *buf, size_t len)
{
    if (!valid || tm == NULL || tm->tm_wday < 0 || tm->tm_wday > 6) {
        put(buf, len, PLACEHOLDER_WEEKDAY);
        return;
    }
    put(buf, len, WEEKDAYS[tm->tm_wday]);
}

void display_format_time_hm(const struct tm *tm, bool valid, char *buf, size_t len)
{
    if (buf == NULL || len == 0) {
        return;
    }
    if (!valid || tm == NULL || tm->tm_hour < 0 || tm->tm_hour > 23 ||
        tm->tm_min < 0 || tm->tm_min > 59) {
        put(buf, len, PLACEHOLDER_TIME_HM);
        return;
    }
    snprintf(buf, len, "%02d:%02d", tm->tm_hour, tm->tm_min);
}

void display_format_time_sec(const struct tm *tm, bool valid, char *buf, size_t len)
{
    if (buf == NULL || len == 0) {
        return;
    }
    if (!valid || tm == NULL || tm->tm_sec < 0 || tm->tm_sec > 59) {
        put(buf, len, PLACEHOLDER_TIME_SEC);
        return;
    }
    snprintf(buf, len, ":%02d", tm->tm_sec);
}

void display_format_temperature(float t, bool valid, char *buf, size_t len)
{
    if (buf == NULL || len == 0) {
        return;
    }
    /* Also rejects NaN: the comparison is false for it. Rounded value must stay within ±99. */
    if (!valid || !(fabsf(t) < 99.5f)) {
        put(buf, len, PLACEHOLDER_TEMP);
        return;
    }
    int rounded = (int)roundf(t);   /* half away from zero; -0.4 becomes 0 */
    if (rounded > 0) {
        snprintf(buf, len, "+%d" DEGREE_UTF8, rounded);
    } else {
        snprintf(buf, len, "%d" DEGREE_UTF8, rounded);
    }
}

int display_icon_index(const char *icon_code)
{
    if (icon_code == NULL || icon_code[0] == '\0' || icon_code[1] == '\0' ||
        icon_code[2] == '\0' || icon_code[3] != '\0') {
        return -1;
    }
    int suffix;
    if (icon_code[2] == 'd') {
        suffix = 0;
    } else if (icon_code[2] == 'n') {
        suffix = 1;
    } else {
        return -1;
    }
    for (int family = 0; family < 9; family++) {
        if (strncmp(icon_code, ICON_FAMILIES[family], 2) == 0) {
            return family * 2 + suffix;
        }
    }
    return -1;
}
