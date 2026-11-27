#pragma once

/* display_format.h — pure text formatting for the LED matrix fields (no ESP-IDF deps).
 *
 * Purpose : turn raw payload values into the exact strings drawn on the panel, with
 *           placeholders when the value is not available yet.
 * Public  : display_format_date/weekday/time_hm/time_sec/temperature(), display_icon_index().
 * Tasks   : T017 (date/weekday/time), T029 (temperature, icon index).
 *
 * All writers always NUL-terminate (if len > 0) and never write more than `len` bytes.
 */

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

void display_format_date(const struct tm *tm, bool valid, char *buf, size_t len);      /* "22.11.2026" | "--.--.----" */
void display_format_weekday(const struct tm *tm, bool valid, char *buf, size_t len);   /* UTF-8 "ПТ" | "--" */
void display_format_time_hm(const struct tm *tm, bool valid, char *buf, size_t len);   /* "22:24" | "--:--" */
void display_format_time_sec(const struct tm *tm, bool valid, char *buf, size_t len);  /* ":18" | ":--" */
void display_format_temperature(float t, bool valid, char *buf, size_t len);           /* "+25°" | "-7°" | "0°" | "--°" */

/* Index (0..17) of an OpenWeather icon code in the weather icon table, or -1 when the code is
 * NULL, empty or not one of the 18 known codes. Reads at most 4 bytes. */
int display_icon_index(const char *icon_code);
