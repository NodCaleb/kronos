# Contract: Display Module (LED Matrix Backend)

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26

Public C interfaces added or changed by this feature. Existing API in
`specs/001-mvp-clock/contracts/module-apis.md` is unchanged unless stated.

---

## `display` public API (`components/display/include/display.h`) — unchanged signatures

```c
esp_err_t display_init(void);
// Initialise the selected backend. LED matrix: configure and start the panel (pins/rotation/
// FM6126A init), clear the canvas, draw static layout elements.
// Returns ESP_OK; ESP_FAIL / ESP_ERR_NO_MEM if the panel driver cannot start (logged). Failure
// is non-fatal: the caller (main.c) logs it and continues; afterwards display_render() and
// display_show_message() are no-ops.

void display_render(const display_payload_t *payload);
// Render the payload. NULL → no-op. Must not block (> a few ms), must not allocate, must not
// call any network/state function. Redraws only fields whose value changed (FR-016).

void display_show_message(const char *line1, const char *line2);
// Boot/error message screen; next display_render() redraws the full layout. NULL lines allowed.
```

## `display_payload.h` — new portable header (see data-model §3)

`display.h` includes it; `main/payload_builder.h` and host tests include it directly.

## `display_format.h` — pure functions (no ESP deps, host-testable)

```c
// All writers always NUL-terminate and never write more than `len` bytes.
void display_format_date(const struct tm *tm, bool valid, char *buf, size_t len);       // "22.11.2026" | "--.--.----"
void display_format_weekday(const struct tm *tm, bool valid, char *buf, size_t len);    // UTF-8 "ПТ" | "--"
void display_format_time_hm(const struct tm *tm, bool valid, char *buf, size_t len);    // "22:24" | "--:--"
void display_format_time_sec(const struct tm *tm, bool valid, char *buf, size_t len);   // ":18" | ":--"
void display_format_temperature(float t, bool valid, char *buf, size_t len);            // "+25°" | "-7°" | "0°" | "--°"
int  display_icon_index(const char *icon_code);                                         // 0..17 or -1
```

Error handling: invalid `tm` fields (out-of-range month/day/wday) → placeholder text.
`display_icon_index(NULL)` and non-matching input return `-1` and never read beyond 3
characters.

## Matrix internal interfaces (not public to other components)

```c
// matrix/panel.h — only implementation: panel_hub75.cpp (extern "C")
esp_err_t panel_init(void);                    // build Hub75Config from Kconfig, driver.begin()
void      panel_blit_rgb888(int x, int y, int w, int h, const uint8_t *rgb, int stride_bytes);
void      panel_clear(void);

// matrix/canvas.h — pure C
typedef struct { uint8_t px[64 * 64 * 3]; } canvas_t;
void canvas_fill_rect(canvas_t *c, int x, int y, int w, int h, uint32_t rgb);
void canvas_draw_rgb888(canvas_t *c, int x, int y, int w, int h, const uint8_t *rgb);
// All primitives clip to canvas bounds.

// matrix/font.h — pure C
int font_draw_utf8(canvas_t *c, const matrix_font_t *f, int x, int y, const char *utf8, uint32_t rgb); // returns drawn width px
int font_measure_utf8(const matrix_font_t *f, const char *utf8);
// Unknown code point → skipped; never reads past NUL.

// matrix/layout.h — pure C
void layout_init(layout_state_t *s, canvas_t *c);   // clear + static lines; invalidate caches
// Returns number of dirty rectangles written to `out` (max LAYOUT_MAX_DIRTY).
int  layout_render(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out);
```

Thread-safety: `display_*` are called from `clock_task` only (as in MVP); no locking inside
the display module.

## Kconfig contract (`components/display/Kconfig.projbuild`)

Exactly one of `CONFIG_KRONOS_DISPLAY_LED_MATRIX` / `CONFIG_KRONOS_DISPLAY_OLED` is set
(choice). Component CMake fails with `message(FATAL_ERROR ...)` if neither is set.

## Logging contract (tag `display`)

| Level | Event |
|-------|-------|
| INFO | `LED matrix initialised (64x64, rot=180, depth=6, free_int=%u largest=%u)` |
| INFO | `weather icon -> 10n`, `status -> yellow "no wifi"` (on change only) |
| WARN | `unknown icon code "<code>"` (once per distinct value) |
| ERROR | `panel_init failed: <esp_err_name>` |
