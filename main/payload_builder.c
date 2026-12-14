/* payload_builder.c — app_state snapshot -> display_payload_t (T020, T031, T038). */

#include "payload_builder.h"
#include <stdio.h>
#include <string.h>
#include "status_builder.h"
#include "time_sync.h"   /* time_format_hms / time_format_date */

#if defined(__GNUC__)
/* condition_text may exceed the display width; truncation is intentional */
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif

#define DEGREE_UTF8 "\xC2\xB0"

static void build_oled_fields(const app_state_t *state, display_payload_t *out)
{
    time_format_hms(&state->local_time,  out->time_str, sizeof(out->time_str));
    time_format_date(&state->local_time, out->date_str, sizeof(out->date_str));

    if (state->weather.freshness == WEATHER_UNAVAILABLE) {
        snprintf(out->weather_summary, sizeof(out->weather_summary), "Weather N/A");
    } else {
        snprintf(out->weather_summary, sizeof(out->weather_summary), "%.0f" DEGREE_UTF8 "  %s",
                 (double)state->weather.current_temp, state->weather.current_condition_text);
    }

    int slots = state->weather.forecast_count < DISPLAY_FORECAST_LINES
                ? state->weather.forecast_count : DISPLAY_FORECAST_LINES;
    for (int i = 0; i < slots; i++) {
        snprintf(out->forecast[i], sizeof(out->forecast[i]), "%s  %.0f" DEGREE_UTF8 "  %s",
                 state->weather.forecast[i].time_label,
                 (double)state->weather.forecast[i].temperature,
                 state->weather.forecast[i].condition_text);
    }
    for (int i = slots; i < DISPLAY_FORECAST_LINES; i++) {
        out->forecast[i][0] = '\0';
    }

    out->weather_stale = (state->weather.freshness == WEATHER_STALE);
    build_status_string(state, out->status, sizeof(out->status));
}

static display_weather_state_t map_weather_state(weather_freshness_t freshness)
{
    switch (freshness) {
        case WEATHER_FRESH: return DISPLAY_WEATHER_FRESH;
        case WEATHER_STALE: return DISPLAY_WEATHER_STALE;
        default:            return DISPLAY_WEATHER_UNAVAILABLE;
    }
}

static void build_matrix_fields(const app_state_t *state, display_payload_t *out)
{
    status_indicator_t indicator;

    out->local_time = state->local_time;
    out->time_valid = (state->time_state == TIME_STATE_SYNCED);

    out->temperature   = state->weather.current_temp;
    out->weather_state = map_weather_state(state->weather.freshness);
    snprintf(out->icon_code, sizeof(out->icon_code), "%s", state->weather.current_icon_code);

    build_status_indicator(state, &indicator);
    out->status_level = indicator.level;
    snprintf(out->status_label, sizeof(out->status_label), "%s", indicator.label);
}

void build_display_payload(const app_state_t *state, display_payload_t *out)
{
    if (state == NULL || out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    build_oled_fields(state, out);
    build_matrix_fields(state, out);
}
