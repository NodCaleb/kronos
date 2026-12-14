#pragma once

/* display_payload.h — portable data passed from clock_task to display_render().
 *
 * Purpose : single payload type shared by both display backends (OLED, LED matrix),
 *           the payload builder in main/, and host tests. No ESP-IDF includes.
 * Public  : display_payload_t, display_weather_state_t, display_status_level_t.
 * Tasks   : T005 (this header), T020/T031/T038 (payload builder fills it).
 *
 * Invariant: the LED matrix backend reads only the "raw values" group; the OLED
 *            backend reads only the "legacy" group.
 */

#include <stdbool.h>
#include <time.h>

/* ── Legacy OLED string sizes ────────────────────────────────────────────── */
#define DISPLAY_TIME_LEN        9   /* "HH:MM:SS\0" */
#define DISPLAY_DATE_LEN        12  /* "Mon DD Mon\0" + pad */
#define DISPLAY_WEATHER_LEN     24
#define DISPLAY_FORECAST_LINES  3
#define DISPLAY_FORECAST_LEN    24
#define DISPLAY_STATUS_LEN      20

/* ── Raw value sizes for the LED matrix backend ──────────────────────────── */
#define DISPLAY_ICON_CODE_LEN     4  /* "01d" + NUL */
#define DISPLAY_STATUS_LABEL_LEN  9  /* up to 8 characters + NUL */

typedef enum {
    DISPLAY_WEATHER_FRESH,
    DISPLAY_WEATHER_STALE,
    DISPLAY_WEATHER_UNAVAILABLE
} display_weather_state_t;

/* Status indicator colour; the value indexes the status icon table. */
typedef enum {
    DISPLAY_STATUS_GRAY,    /* time not yet synced since boot        */
    DISPLAY_STATUS_YELLOW,  /* synced but degraded                   */
    DISPLAY_STATUS_GREEN    /* synced, Wi-Fi up, weather fresh       */
} display_status_level_t;

typedef struct {
    /* --- legacy OLED strings (filled for the OLED backend) --- */
    char time_str[DISPLAY_TIME_LEN];                              /* "14:32:07" */
    char date_str[DISPLAY_DATE_LEN];                              /* "Sun 03 Aug" */
    char weather_summary[DISPLAY_WEATHER_LEN];                    /* "21°C  Few clouds" */
    char forecast[DISPLAY_FORECAST_LINES][DISPLAY_FORECAST_LEN];  /* "15:00  19°C  Rain" */
    char status[DISPLAY_STATUS_LEN];                              /* "Wi-Fi: offline" */
    bool weather_stale;

    /* --- raw values for the LED matrix backend --- */
    struct tm               local_time;      /* valid only if time_valid */
    bool                    time_valid;      /* time synced since boot */
    float                   temperature;     /* valid only if weather_state != UNAVAILABLE */
    display_weather_state_t weather_state;
    char                    icon_code[DISPLAY_ICON_CODE_LEN];   /* "" if none */
    display_status_level_t  status_level;
    char                    status_label[DISPLAY_STATUS_LABEL_LEN];
} display_payload_t;
