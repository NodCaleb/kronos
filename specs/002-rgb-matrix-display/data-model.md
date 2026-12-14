# Data Model: RGB LED Matrix Display

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26

Extends the MVP model in `specs/001-mvp-clock/data-model.md`. Only new or changed entities
are listed. Types are C; names follow ESP-IDF style.

---

## 1. Weather Snapshot (changed) — `components/app_state/include/app_state.h`

```c
#define WEATHER_ICON_CODE_LEN  4   /* "01d" + NUL */

typedef struct {
    float               current_temp;
    int                 current_condition_code;
    char                current_icon_code[WEATHER_ICON_CODE_LEN]; /* NEW: "01d".."50n" or "" */
    char                current_condition_text[WEATHER_CONDITION_TEXT_LEN];
    hourly_slot_t       forecast[WEATHER_FORECAST_SLOTS];
    uint8_t             forecast_count;
    int64_t             fetch_timestamp_s;
    weather_freshness_t freshness;
} weather_data_t;
```

| Field | Rule |
|-------|------|
| `current_icon_code` | Copied verbatim from `current.weather[0].icon` if it is a string ≤ 3 chars; otherwise `""` (warning logged). Not validated here. |

State transitions: unchanged (FRESH → STALE after 2× refresh interval; UNAVAILABLE until the
first valid parse). A failed parse never modifies the snapshot (including the icon code).

## 2. Status Indicator (new) — `main/status_builder.h`

The level enum lives in the portable `display_payload.h` (so `display` never includes `main/`):

```c
/* components/display/include/display_payload.h */
typedef enum {
    DISPLAY_STATUS_GRAY,    /* time not yet synced since boot  → status_gray   */
    DISPLAY_STATUS_YELLOW,  /* synced but degraded            → status_yellow */
    DISPLAY_STATUS_GREEN    /* synced, Wi-Fi up, weather fresh → status_green  */
} display_status_level_t;

/* main/status_builder.h */
#define STATUS_LABEL_LEN 9   /* ≤ 8 chars + NUL (FR-013) */

typedef struct {
    display_status_level_t level;
    char                   label[STATUS_LABEL_LEN];
} status_indicator_t;
```

**Mapping (first match wins, FR-014)**

| # | Condition | Level | Label |
|---|-----------|-------|-------|
| 1 | `time_state != TIME_STATE_SYNCED` | GRAY | `no sync` |
| 2 | `wifi_state != WIFI_STATE_CONNECTED` | YELLOW | `no wifi` |
| 3 | `weather.freshness == WEATHER_UNAVAILABLE` | YELLOW | `no wx` |
| 4 | `weather.freshness == WEATHER_STALE` | YELLOW | `stale` |
| 5 | otherwise | GREEN | `synced` |

`status_red.bmp` is shipped in the sample but unused. "Wi-Fi down" (row 2) covers `WIFI_STATE_INIT`, `CONNECTING` and `OFFLINE`.

## 3. Display Payload (changed) — `components/display/include/display_payload.h`

Portable header (no ESP-IDF includes) so host tests and both backends share it.

```c
typedef enum { DISPLAY_WEATHER_FRESH, DISPLAY_WEATHER_STALE, DISPLAY_WEATHER_UNAVAILABLE }
    display_weather_state_t;

typedef struct {
    /* --- legacy OLED strings (unchanged, filled for the OLED backend) --- */
    char time_str[DISPLAY_TIME_LEN];
    char date_str[DISPLAY_DATE_LEN];
    char weather_summary[DISPLAY_WEATHER_LEN];
    char forecast[DISPLAY_FORECAST_LINES][DISPLAY_FORECAST_LEN];
    char status[DISPLAY_STATUS_LEN];
    bool weather_stale;

    /* --- raw values for the LED matrix backend (NEW) --- */
    struct tm               local_time;        /* valid only if time_valid */
    bool                    time_valid;        /* TIME_STATE_SYNCED */
    float                   temperature;       /* valid only if weather_state != UNAVAILABLE */
    display_weather_state_t weather_state;
    char                    icon_code[4];      /* "" if none */
    display_status_level_t  status_level;
    char                    status_label[9];
} display_payload_t;
```

Invariant: the matrix backend reads only the NEW group; the OLED backend only the legacy group.

## 4. Matrix Field Model — `components/display/matrix/layout.h`

Each on-screen field is described by a constant record (no hardcoded values in logic):

| Field | Rect / anchor (x,y) | Font | Color | Content source |
|-------|---------------------|------|-------|----------------|
| `date` | 2, 4 | 6×12 | `0xFFFFFF` | `display_format_date()` |
| `weekday` | 51, 14 | 6×9 | `0x00FFFF` | `display_format_weekday()` |
| `time_hm` | 1, 18 | 9×18B | `0xFFFFFF` | `display_format_time_hm()` |
| `time_sec` | 45, 22 | 6×9 | `0x999999` | `display_format_time_sec()` |
| `temperature` | right-aligned to x=65, y=41 | 10×20 | `0xFFFFFF` fresh / dim gray `0x666666` stale (value is a Kconfig-free constant in `layout.c`) | `display_format_temperature()` |
| `weather_icon` | 1, 30 (24×24) | bitmap | per icon | `display_icon_index()` |
| `status_icon` | 2, 58 (4×4) | bitmap | gray/yellow/green | payload `status_level` |
| `status_label` | 8, 60 | 4×6 | `0x666666` | payload `status_label` |
| static lines | y=12 w=43 `0x639BFF`; y=27 w=60 `0x639BFF`; y=55 w=60 `0x696A6A`; x=2 | — | — | drawn once |

Per-field cache: last rendered string/icon index/level/stale flag; a change ⇒ clear rect,
redraw, mark dirty (research R6). Clipping: draw calls never write outside the field's
reserved rectangle or the canvas.

## 5. Display Strings (formats, `display_format.h`)

| Output | Format | Placeholder (not synced / unavailable) |
|--------|--------|----------------------------------------|
| date | `DD.MM.YYYY` | `--.--.----` |
| weekday | UTF-8 `ВС ПН ВТ СР ЧТ ПТ СБ` by `tm_wday` | `--` |
| time hours:minutes | `HH:MM` 24 h | `--:--` |
| seconds | `:SS` | `:--` |
| temperature | `+25°`, `-7°`, `0°`; round half away from zero; `-0`→`0`; \|t\|>99 or NaN | `--°` |
| icon index | 0..17 for the 18 valid codes; `-1` otherwise | `-1` (blank) |

Valid icon codes: `01 02 03 04 09 10 11 13 50` × `d n` = 18.

## 6. Panel Configuration — `components/display/Kconfig.projbuild`

| Kconfig symbol | Default | Notes |
|----------------|---------|-------|
| `KRONOS_DISPLAY_LED_MATRIX` / `KRONOS_DISPLAY_OLED` | LED matrix | choice, build-time |
| `KRONOS_MATRIX_WIDTH` / `_HEIGHT` | 64 / 64 | |
| `KRONOS_MATRIX_ROTATION` | 180 | 0/90/180/270 |
| `KRONOS_MATRIX_BRIGHTNESS` | 255 | fixed at build time |
| `KRONOS_MATRIX_PIN_R1..B2, A..E, LAT, OE, CLK` | table in research R3 | GPIO numbers |
| `CONFIG_HUB75_BIT_DEPTH_6` (driver choice; sets `CONFIG_HUB75_BIT_DEPTH=6`) | 6 | via sdkconfig.defaults |

## 7. Generated Assets — `components/display/matrix/assets/`

| Symbol | Type | Source |
|--------|------|--------|
| `font_4x6`, `font_6x9`, `font_6x12`, `font_9x18b`, `font_10x20` | `matrix_font_t` (glyph table: code point, advance, bbox, bit rows) | `python_screen_sample/fonts/*.bdf` subsets |
| `weather_icons[18]` | `{ const char code[4]; const uint8_t rgb[1728]; }` | `images/<code>.bmp` |
| `status_icons[3]` | `{ rgb[48] }` indexed by `display_status_level_t` (gray/yellow/green) | `images/status_*.bmp` |

Relationships: `display_payload_t` → (`display_format`, `assets`) → `canvas` → `panel`.
