# Module Reference: Kronos MVP

**Version**: 0.1.0 | **Framework**: ESP-IDF v5.x

Each module is an ESP-IDF component under `components/<name>/`. Every module exposes
exactly one public header at `components/<name>/include/<name>.h`. No `.c`-to-`.c`
cross-component includes exist.

---

## `app_config`

**Directory**: `components/app_config/`  
**Purpose**: Load and validate device configuration. The sole module that reads `secrets.h`
and touches NVS namespace `kronos_cfg`. All other modules receive config via pointer at
init time.

**FreeRTOS task**: None — synchronous, called once during boot.

**Public API**:

```c
esp_err_t app_config_load(device_config_t *out_config);
// Load config from NVS. On first boot, writes values from secrets.h.
// Returns: ESP_OK or ESP_ERR_NVS_* on storage error.

esp_err_t app_config_validate(const device_config_t *config);
// Validate all fields per rules below. Host-testable — no ESP32 platform deps.
// Returns: ESP_OK or ESP_ERR_INVALID_ARG (with ESP_LOGE description).
```

**Validation rules** (`app_config_validate`):
- `wifi_ssid` must be non-empty
- `weather_api_url` must start with `https://`
- `weather_refresh_interval_s`: 60–3600
- `request_timeout_ms`: 1000–30000
- `wifi_max_retry_interval_s`: 1–300

**Usage example**:
```c
device_config_t config;
ESP_ERROR_CHECK(app_config_load(&config));
// config is now ready to pass to other module _init() calls
```

---

## `app_state`

**Directory**: `components/app_state/`  
**Purpose**: Shared runtime state for the device. Single `app_state_t` instance protected
by a FreeRTOS mutex. All inter-task state sharing passes through this module.

**FreeRTOS task**: None — provides mutex-protected accessors used by all tasks.

**Public API**:

```c
esp_err_t app_state_init(void);
// Create the shared app_state_t and its FreeRTOS mutex. Call once at boot.

void app_state_lock(void);
void app_state_unlock(void);
// Acquire/release the mutex. MUST be paired. Used by writer tasks.

app_state_t *app_state_get(void);
// Return pointer to shared state. MUST only be called while holding the mutex.

bool app_state_try_read(app_state_t *out, TickType_t timeout);
// Copy shared state into *out with a mutex timeout.
// Returns false if mutex not acquired within timeout (clock_task uses 5 ms).
```

**Key fields in `app_state_t`**:

| Field | Type | Owner |
|---|---|---|
| `wifi_state` | `wifi_state_t` | `wifi_task` writes |
| `time_state` | `time_sync_state_t` | `ntp_task` writes |
| `local_time` | `struct tm` | `clock_task` writes |
| `weather` | `weather_data_t` | `weather_task` writes |
| `last_weather_update_s` | `int64_t` | `weather_task` writes |
| `status_message[64]` | `char[]` | `clock_task` writes via `build_status_string()` |

**Usage example** (writer task):
```c
app_state_lock();
app_state_t *s = app_state_get();
s->wifi_state = WIFI_STATE_CONNECTED;
app_state_unlock();
```

**Usage example** (reader — `clock_task`):
```c
app_state_t snapshot;
if (app_state_try_read(&snapshot, pdMS_TO_TICKS(5))) {
    // use snapshot fields
}
```

---

## `error_handler`

**Directory**: `components/error_handler/`  
**Purpose**: Uniform error reporting across all modules. Two severity levels: warn (log
only) and fatal (log + 1 s delay + `esp_restart()`).

**FreeRTOS task**: None.

**Public API**:

```c
void error_handler_fatal(const char *tag, const char *message, esp_err_t err);
// Log ESP_LOGE, delay 1 s, call esp_restart().

void error_handler_warn(const char *tag, const char *message, esp_err_t err);
// Log ESP_LOGW. No restart.
```

**Usage example**:
```c
esp_err_t ret = nvs_flash_init();
if (ret != ESP_OK) {
    error_handler_fatal("APP_CONFIG", "NVS init failed", ret);
}
```

---

## `wifi_manager`

**Directory**: `components/wifi_manager/`  
**Purpose**: Wi-Fi station init, connection management, and automatic reconnect with
exponential back-off (1 s → doubles → capped at `config->wifi_max_retry_interval_s`).
Provides an `EventGroupHandle_t` for other tasks to synchronise on Wi-Fi transitions.

**FreeRTOS task**: `wifi_task` — priority 4, 4 KB stack.

**Event bits exported**:
```c
#define WIFI_CONNECTED_BIT    BIT0
#define WIFI_DISCONNECTED_BIT BIT1
```

**Public API**:

```c
esp_err_t wifi_manager_init(const device_config_t *config);
// Init esp_wifi stack in station mode; register event handlers; create EventGroup.
// Returns: ESP_OK or ESP_ERR_*.

void wifi_manager_start(void);
// Spawn wifi_task. Call once after wifi_manager_init().

wifi_state_t wifi_manager_get_state(void);
// Thread-safe read of current Wi-Fi state.

EventGroupHandle_t wifi_manager_get_event_group(void);
// Returns the EventGroup used for WIFI_CONNECTED_BIT / WIFI_DISCONNECTED_BIT.
```

**Usage example**:
```c
ESP_ERROR_CHECK(wifi_manager_init(&config));
wifi_manager_start();
// pass event group to time_sync and weather_service:
EventGroupHandle_t eg = wifi_manager_get_event_group();
```

---

## `time_sync`

**Directory**: `components/time_sync/`  
**Purpose**: SNTP initialisation, POSIX TZ string application, periodic re-sync every
3 hours, and host-testable time formatting helpers.

**FreeRTOS task**: `ntp_task` — priority 3, 3 KB stack. Waits on `WIFI_CONNECTED_BIT`
before first sync.

**Source files**:
- `time_sync.c` — ESP32 platform code (SNTP, task spawn)
- `time_format.c` — host-testable formatting helpers (no ESP32 deps)

**Public API**:

```c
esp_err_t time_sync_init(const device_config_t *config);
// Configure esp_sntp with config->ntp_server; apply POSIX TZ via setenv/tzset.

void time_sync_start(void);
// Spawn ntp_task.

time_sync_state_t time_sync_get_state(void);
// Returns TIME_STATE_SYNCED or TIME_STATE_NOT_SYNCED.

bool time_sync_get_local_time(struct tm *out_tm);
// Fills *out_tm with current local time via localtime_r(). Returns true if synced.
// Safe to call from any task — no mutex required.

int time_format_hms(const struct tm *t, char *buf, size_t len);
// Format as "HH:MM:SS". Returns chars written (excluding NUL). Host-testable.

int time_format_date(const struct tm *t, char *buf, size_t len);
// Format as "Mon DD Mon" e.g. "Sun 03 Aug". Host-testable.
```

**Usage example**:
```c
ESP_ERROR_CHECK(time_sync_init(&config));
time_sync_start();

// In clock_task:
struct tm t;
if (time_sync_get_local_time(&t)) {
    time_format_hms(&t, payload.time_str, sizeof(payload.time_str));
    time_format_date(&t, payload.date_str, sizeof(payload.date_str));
}
```

---

## `weather_service`

**Directory**: `components/weather_service/`  
**Purpose**: Periodic HTTPS fetch from OpenWeatherMap One Call 3.0, cJSON parsing into
`weather_data_t`, stale-data retention on failure, and freshness tracking.

**FreeRTOS task**: `weather_task` — priority 3, 6 KB stack (larger for TLS + cJSON stack
frames). Waits on `WIFI_CONNECTED_BIT` before first fetch.

**Source files**:
- `weather_service.c` — ESP32 platform code (HTTP client, task, staleness logic)
- `weather_parser.c` — host-testable JSON parser (no ESP32 deps, guarded by `#ifdef HOST_BUILD`)

**Public API**:

```c
esp_err_t weather_service_init(const device_config_t *config, app_state_t *state);
// Store config and state pointers; construct HTTPS request URL.

void weather_service_start(void);
// Spawn weather_task.

esp_err_t weather_parse(const char *json, size_t len, weather_data_t *out);
// Parse One Call 3.0 JSON into *out. Host-testable.
// Returns: ESP_OK on success; ESP_ERR_INVALID_RESPONSE on any rejection rule.
// Does NOT modify *out on failure — caller retains prior data.
```

**Rejection rules** (enforced by `weather_parse`):
- Missing or empty `current` object → reject
- Empty `hourly` array → reject
- `current.weather[0].id == 0` → reject
- Any required field absent → reject

**Icon code** (not a rejection rule): `current.weather[0].icon` is copied to
`weather_data_t.current_icon_code` when it is a string of 1–3 characters; a missing, over-long or
non-string value leaves it `""` and logs a warning. The LED matrix display maps it to
`<code>.bmp` (`01d`…`50n`).

**HTTP error handling** (in `weather_task`):
- HTTP 401 → `ESP_LOGE` + mark `WEATHER_UNAVAILABLE`
- HTTP 429 → `ESP_LOGW` + back-off
- HTTP 5xx → `ESP_LOGW` + retain stale data
- Timeout / TLS error → `ESP_LOGW` + retain stale data

**Usage example**:
```c
ESP_ERROR_CHECK(weather_service_init(&config, app_state_get()));
weather_service_start();
```

---

## `display`

**Directory**: `components/display/`  
**Purpose**: All rendering. One backend is compiled, chosen at build time by Kconfig
(`CONFIG_KRONOS_DISPLAY_LED_MATRIX`, default, or `CONFIG_KRONOS_DISPLAY_OLED`).
Accepts only a `display_payload_t` struct — zero direct calls to any network, NTP, or
weather API (Constitution Principle V).

**FreeRTOS task**: None — `display_render()` is called from `clock_task` every second.
The LED matrix is refreshed continuously by the `esp-hub75` I2S DMA driver without a task.

**Source files**:

| File | Backend | Role |
|---|---|---|
| `include/display.h` | both | public API (`display_init`, `display_render`, `display_show_message`, `display_set_brightness`) |
| `include/display_payload.h` | both | portable `display_payload_t`, `display_status_level_t` (no ESP-IDF includes) |
| `display_oled.c` | OLED | SSD1306 text pages (`nopnop2002/ssd1306`) |
| `include/display_format.h`, `display_format.c` | matrix | date/weekday/time/temperature strings, `display_icon_index()` |
| `matrix/display_matrix.c` | matrix | `display.h` implementation: shadow canvas, dirty-rect blits, boot messages |
| `matrix/layout.[ch]` | matrix | reference layout constants, per-field caches, dirty rectangles |
| `matrix/canvas.[ch]`, `matrix/font.[ch]`, `matrix/icons.h` | matrix | clipped RGB888 canvas, UTF-8 bitmap-font renderer, icon types |
| `matrix/panel.h`, `matrix/panel_hub75.cpp` | matrix | only file that uses the `esp-hub75` driver |
| `matrix/assets/*.c`, `assets.h` | matrix | fonts and icons generated by `tools/gen_assets.py` |
| `Kconfig.projbuild` | both | backend choice, panel size/rotation/brightness, GPIO pins |

**Public API**:

```c
esp_err_t display_init(void);
// LED matrix: start the panel and show the boot message. OLED: init I2C/SSD1306 and splash.
// Failure is non-fatal: main.c logs it and continues; afterwards display_render() and
// display_show_message() are no-ops (LED matrix backend).

void display_render(const display_payload_t *payload);
// Render the payload. LED matrix: redraws only changed fields and blits only their
// rectangles. OLED: partial redraw of the time page. Never blocks or allocates.

void display_show_message(const char *line1, const char *line2);
// Boot/error message; the next display_render() redraws the full layout.

void display_set_brightness(uint8_t level);
// Panel brightness 1-255 (0 is clamped to 1). Thread-safe with respect to display_render().
// No-op without a working panel and on the OLED backend.
```

**`display_payload_t` fields** (`display_payload.h`):

| Field | Type | Used by | Content |
|---|---|---|---|
| `time_str` | `char[]` | OLED | `"HH:MM:SS"` |
| `date_str` | `char[]` | OLED | `"Mon DD Mon"` |
| `weather_summary` | `char[]` | OLED | `"21°C  Few clouds"` or `"Weather N/A"` |
| `forecast[DISPLAY_FORECAST_LINES]` | `char[][]` | OLED | `"15:00  19°C  Rain"` per slot |
| `status` | `char[]` | OLED | footer status string (see `build_status_string`) |
| `weather_stale` | `bool` | OLED | `weather.freshness == WEATHER_STALE` |
| `local_time` / `time_valid` | `struct tm` / `bool` | matrix | local time; `time_valid` only after the first NTP sync |
| `temperature` | `float` | matrix | valid unless `weather_state == DISPLAY_WEATHER_UNAVAILABLE` |
| `weather_state` | `display_weather_state_t` | matrix | FRESH / STALE / UNAVAILABLE |
| `icon_code` | `char[4]` | matrix | OpenWeather code (`"10n"`) or `""` |
| `status_level` / `status_label` | `display_status_level_t` / `char[9]` | matrix | gray / yellow / green and ≤ 8-char label |

**LED matrix layout** (64×64, from `python_screen_sample/code.py`): date `DD.MM.YYYY`, Cyrillic
weekday, `HH:MM` and `:SS`, temperature (`+25°`, right-aligned), 24×24 weather icon
(`<OpenWeather code>.bmp`), status icon and label. Before the first sync the fields show
`--.--.----`, `--`, `--:--`, `:--` and the gray status icon. Stale weather shows the temperature in
dim gray with the last icon; unavailable weather shows `--°` and no icon.

**Logging** (tag `display`): `LED matrix initialised (...)` with heap figures, `weather icon -> 10n`
and `status -> yellow "no wifi"` on change only, `unknown icon code "<code>"` (once per code),
`panel_init failed: <error>`.

**Usage example**:
```c
display_init();   // may fail without a panel; the firmware keeps running

// In clock_task:
display_payload_t payload;
build_display_payload(&snapshot, &payload);   // main/payload_builder.c
display_render(&payload);
```

---

## `ambient_light`

**Directory**: `components/ambient_light/`  
**Purpose**: Optional dynamic brightness for the LED matrix. A photo resistor in a voltage divider
is read on an ADC1 pin; the level is passed to a callback (`display_set_brightness`, wired in
`main.c`), so the component does not depend on `display`. Compiled only when
`CONFIG_KRONOS_AUTO_BRIGHTNESS` is set.

**FreeRTOS task**: `ambient_light_task`, priority 2, 3 KB stack, one sample every 50 ms.

**Source files**:

| File | Role |
|---|---|
| `include/ambient_light.h`, `ambient_light.c` | `ambient_light_start()`, the task, policy built from Kconfig |
| `brightness_ctrl.[ch]` | pure C: squared mapping, smoothing, dead-band, fault fallback (host-tested) |
| `light_sensor.[ch]` | ADC1 one-shot reading in millivolts, calibration, optional inversion |
| `ambient_light_config.h` | build-time checks: min ≤ max, dark < bright, pin not used by the panel |
| `Kconfig.projbuild` | *Kronos Ambient Light* options (see `docs/RGB-matrix.md`) |

**Public API**:

```c
typedef void (*ambient_light_apply_fn)(uint8_t level);

esp_err_t ambient_light_start(ambient_light_apply_fn apply);
// Init the ADC, apply the first level synchronously, start the task. An ADC init failure
// applies the fallback level (CONFIG_KRONOS_MATRIX_BRIGHTNESS), logs a warning and keeps
// retrying; returns ESP_OK. ESP_ERR_INVALID_ARG for a NULL callback or invalid configuration.
```

**Logging** (tag `ambient`): the settings at start, one warning when the sensor becomes unusable
(20 failed reads in a row), one info line when it recovers (20 good reads), and the optional
calibration line once per second (`KRONOS_LIGHT_CALIBRATION_LOG`).

**Usage example** (`main.c`):
```c
#if CONFIG_KRONOS_AUTO_BRIGHTNESS
ambient_light_start(display_set_brightness);
#endif
```

---

## `status_builder` (main helper)

**File**: `main/status_builder.c` / `main/status_builder.h`  
**Purpose**: Derive the OLED footer string and the LED matrix status indicator from
`wifi_state`, `time_state`, and `weather.freshness`. Extracted from `main.c` for host
testability.

**Functions**:
```c
void build_status_string(const app_state_t *state, char *buf, size_t len);   // OLED
void build_status_indicator(const app_state_t *state, status_indicator_t *out); // LED matrix
```

**OLED priority table** (`build_status_string`, first match wins):

| Condition | Output |
|---|---|
| `wifi == WIFI_STATE_CONNECTING` | `"Wi-Fi: connecting"` |
| `wifi == WIFI_STATE_OFFLINE` and `time == TIME_STATE_NOT_SYNCED` | `"Offline, no sync"` |
| `wifi == WIFI_STATE_OFFLINE` | `"Wi-Fi: offline"` |
| Connected + `time == TIME_STATE_NOT_SYNCED` | `"Time: syncing"` |
| Connected + synced + `WEATHER_STALE` | `"Weather stale"` |
| Connected + synced + `WEATHER_UNAVAILABLE` | `"Weather N/A"` |
| Connected + synced + `WEATHER_FRESH` | `"Synced"` |

**LED matrix indicator** (`build_status_indicator`, first match wins; "Wi-Fi down" means
`INIT`, `CONNECTING` or `OFFLINE`):

| Condition | Level | Label |
|---|---|---|
| time not synced since boot | gray | `no sync` |
| Wi-Fi down | yellow | `no wifi` |
| weather unavailable | yellow | `no wx` |
| weather stale | yellow | `stale` |
| otherwise | green | `synced` |

---

## `payload_builder` (main helper)

**File**: `main/payload_builder.c` / `main/payload_builder.h`  
**Purpose**: Map an `app_state_t` snapshot to the complete `display_payload_t` (legacy OLED
strings and the raw LED matrix values). Host-testable; the only place where state becomes display
data.

```c
void build_display_payload(const app_state_t *state, display_payload_t *out);
```
