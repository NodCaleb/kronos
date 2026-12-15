# Contract: Module Interfaces

Kronos has no network or user-facing API for this feature; the contracts are the C headers between
modules. All functions are documented in the headers (Principle VI).

## `display.h` (modified, `components/display/include/display.h`)

```c
/* Set the panel brightness (1-255, same unit as CONFIG_KRONOS_MATRIX_BRIGHTNESS).
 * Thread-safe with respect to display_render(). 0 is clamped to 1. No-op when the display failed
 * to initialise and on the OLED backend. Does not block for more than the panel mutex hold time. */
void display_set_brightness(uint8_t level);
```

## `panel.h` (modified, `components/display/matrix/panel.h`)

```c
/* Apply brightness 1-255 to the HUB75 driver. Takes the same mutex as blit/clear. */
void panel_set_brightness(uint8_t level);
```

The host test stub for `panel_*` (in `tests/host/test_display_matrix.c`) gains this symbol.

## `ambient_light.h` (new, `components/ambient_light/include/ambient_light.h`)

```c
typedef void (*ambient_light_apply_fn)(uint8_t level);

/* Initialise the ADC sensor, take the first sample, apply the resulting level through `apply`
 * (synchronously, before returning) and start ambient_light_task (priority 2, 3 KB stack).
 * If the ADC cannot be initialised, applies the fallback level, logs a warning and still starts
 * the task so it can recover; returns ESP_OK in that case.
 * Returns ESP_ERR_INVALID_ARG if apply is NULL, ESP_ERR_NO_MEM if the task cannot be created. */
esp_err_t ambient_light_start(ambient_light_apply_fn apply);
```

Compiled only when `CONFIG_KRONOS_AUTO_BRIGHTNESS` is set; `main.c` calls it inside
`#if CONFIG_KRONOS_AUTO_BRIGHTNESS`.

## `light_sensor.h` (new, internal to the component)

```c
esp_err_t light_sensor_init(void);                 /* ADC1 channel from CONFIG gpio, calibration */
esp_err_t light_sensor_read_mv(int *mv_out);       /* 0..3100, already inverted if configured */
```

## `brightness_ctrl.h` (new, pure C, no ESP-IDF includes)

```c
typedef struct { uint8_t min_level, max_level, fallback_level;
                 uint16_t dark_mv, bright_mv, alpha_q8; } brightness_cfg_t;
typedef struct brightness_ctrl brightness_ctrl_t;   /* defined in the header; see data-model.md */

typedef enum { BRIGHTNESS_EVT_NONE = 0, BRIGHTNESS_EVT_LEVEL_CHANGED = 1,
               BRIGHTNESS_EVT_FAULT_ENTERED = 2, BRIGHTNESS_EVT_FAULT_CLEARED = 4 } brightness_evt_t;

bool     brightness_cfg_valid(const brightness_cfg_t *cfg);
uint8_t  brightness_ctrl_map(const brightness_cfg_t *cfg, int mv);
void     brightness_ctrl_init(brightness_ctrl_t *c, const brightness_cfg_t *cfg);
/* ok=false means the ADC read failed (mv ignored). Returns a bitmask of brightness_evt_t. */
unsigned brightness_ctrl_update(brightness_ctrl_t *c, bool ok, int mv);
uint8_t  brightness_ctrl_level(const brightness_ctrl_t *c);
```

## Dependency direction

```text
main ─► ambient_light ─► (esp_adc, freertos, log)
main ─► display
```

`ambient_light` does not depend on `display`; `main.c` passes `display_set_brightness` as the callback.
No cycles.
