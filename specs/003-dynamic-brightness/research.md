# Research: Dynamic Display Brightness from Ambient Light

All Technical Context unknowns are resolved below. Findings come from the existing code
(`components/display`, `main/main.c`), the pinned `esphome/esp-hub75` driver in
`managed_components/`, and ESP-IDF v5.5 headers.

## R1. Which pin and ADC API

- **Decision**: ADC1 via the ESP-IDF one-shot driver (`esp_adc/adc_oneshot.h`), attenuation
  `ADC_ATTEN_DB_12`, 12-bit. Default pin **GPIO34** (ADC1_CH6, input-only). Kconfig restricts the
  pin to ADC1-capable GPIOs (32-39). The channel is derived at runtime with
  `adc_oneshot_io_to_channel()`, so changing the pin needs no code change.
- **Rationale**: ADC2 cannot be used while Wi-Fi is on, so only ADC1 (GPIO32-39) is valid.
  The panel already uses GPIO32 (G2) and GPIO33 (OE) (`Kconfig.projbuild`, `docs/RGB-matrix.md`).
  GPIO34/35/36/39 are free. GPIO34 is input-only, so it cannot be accidentally driven.
  GPIO34-39 have no internal pull resistors, which is fine for a divider.
- **Alternatives considered**: ADC2 pins (Wi-Fi conflict); a digital LDR module / I2C lux sensor
  (not what the owner has); an RC-timing read on a normal GPIO (noisy, needs a pin that is not free).

## R2. Voltage conversion

- **Decision**: `adc_oneshot_read()` + `adc_cali_create_scheme_line_fitting()` (supported on the
  ESP32 target) to get millivolts. If calibration cannot be created, fall back to a linear
  conversion `raw * 3100 / 4095` and log one warning.
- **Rationale**: Thresholds expressed in millivolts are easy to calibrate from the log and are
  independent of the ADC bit width. The ESP32 ADC is non-linear near the rails; line fitting
  improves it, and the useful thresholds sit mid-range anyway.
- **Alternatives considered**: raw counts as thresholds (less intuitive, not portable across attenuation).

## R3. Wiring orientation

- **Decision**: One Kconfig bool `KRONOS_LIGHT_SENSOR_INVERTED` (default `n`).
  - `n`: 3V3 → photo resistor → **ADC pin** → fixed resistor → GND. Brighter light means a lower
    photo resistor value, so the pin voltage **rises** with light.
  - `y`: fixed resistor on the 3V3 side, photo resistor to GND. The pin voltage falls with light, so
    the adapter reports `3100 - mv` and the rest of the logic is unchanged.
- **Rationale**: The request does not say which way the divider is built. Supporting both costs one
  subtraction and prevents a "works backwards" support case.
- **Alternatives considered**: allowing `dark_mv > bright_mv` (conflicts with FR-007 validation and
  makes the curve code harder to reason about).

## R4. Light-to-brightness mapping ("sensitivity")

- **Decision**: Input range [`dark_mv`, `bright_mv`] maps to output range [`min_level`, `max_level`].
  `t = clamp((mv - dark_mv) / (bright_mv - dark_mv), 0..1)`;
  `level = min + (max - min) * t²` (integer math, `t` in Q16). Defaults: `dark_mv` 150,
  `bright_mv` 1500, `min` 8, `max` 255 (existing `KRONOS_MATRIX_BRIGHTNESS`).
- **Rationale**: User asked for min/max and/or sensitivity; both are provided because they describe the
  two ends of the mapping. The squared curve spends more of the range on the dim end because panel
  luminance is linear in the OE duty while eye response is roughly logarithmic; a linear map would make
  small light changes in a dim room almost invisible and the same changes in a bright room too coarse.
  Monotonic by construction (FR-003). Out-of-range inputs clamp (saturation, edge case).
- **Alternatives considered**: linear map (simple, perceptually poor); log map (needs `log`/lookup
  table, more flash, no clear gain over `t²`); a user-selectable curve (speculative, Principle XII).

## R5. Noise rejection, fade and hysteresis

- **Decision**: Fixed 50 ms sampling period. Each sample feeds an integer exponential moving average
  with time constant `KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS` (default 1000 ms, range 200-10000):
  `alpha_q8 = 256 * 50 / (tau + 50)`. The output level is the mapping of the *filtered* value. A
  dead-band of 2 levels suppresses hunting: the applied level changes only when the new target differs
  from the applied level by at least 2, or the target is `min` / `max` (so the end points are always
  reached). The first valid sample seeds the filter and the level directly (no ramp from the fallback),
  so a dark boot starts dark.
- **Rationale**: 20 Hz sampling against 100/120 Hz mains flicker plus a ~1 s EMA averages flicker out
  (US2). 3 x tau ≈ 3 s gives 95 % of a step, inside SC-001 (5 s). The EMA output is already a smooth fade,
  so no extra slew limiter is needed. Dead-band plus the EMA satisfy the "reading exactly at a threshold"
  edge case.
- **Alternatives considered**: per-sample oversampling in a busy loop (blocks the task, no benefit);
  median filter (more RAM/code; EMA is enough); separate slew limiter (redundant).

## R6. Where brightness is applied (hardware-safe path)

- **Decision**: Add `panel_set_brightness(uint8_t level)` to the panel adapter
  ([panel.h](../../components/display/matrix/panel.h)), implemented in `panel_hub75.cpp` with
  `Hub75Driver::set_brightness()`; expose `display_set_brightness(uint8_t)` in
  [display.h](../../components/display/include/display.h). Brightness range is 1-255 (0 is "display
  off" in the driver and is never requested).
- **Rationale**: Principle V: only the `display` module may touch display hardware. `set_brightness()` is
  the same unit as the existing `KRONOS_MATRIX_BRIGHTNESS` (basis brightness, OE timing in BCM planes), so
  the fixed and dynamic settings stay consistent.
- **Alternatives considered**: `set_intensity(float)` (finer-grained, does not change the refresh rate;
  see risk R-A below, it is the fallback if low levels look wrong on the panel).

## R7. Concurrency between brightness changes and drawing

- **Decision**: In `panel_hub75.cpp` serialize `panel_blit_rgb888`, `panel_clear` and
  `panel_set_brightness` with one static FreeRTOS mutex (created in `panel_init`). The OLED backend
  gets a no-op `display_set_brightness`.
- **Rationale**: `I2sDma::set_brightness_oe()` rewrites OE bits in the *same* 16-bit DMA words that
  `draw_pixels()` writes (single buffer, `double_buffer = false`), both as read-modify-write. Rendering
  runs in `clock_task` and the brightness task is a different task, so without a lock a pixel update
  could be lost. Because the layout only redraws changed fields, a lost update would persist until the
  next change of that field. A mutex held for a few hundred microseconds is cheap and removes the race.
- **Alternatives considered**: deferring the change into `display_render()` (limits fades to 1 Hz,
  visible stepping); double buffering (large DMA RAM cost, Principle I).

## R8. Task model and module placement

- **Decision**: New component `components/ambient_light/` with three parts:
  - `brightness_ctrl.c/.h`: pure logic (mapping, filter, dead-band, fault state), no ESP-IDF includes.
    Host-testable (Principle IX).
  - `light_sensor.c/.h`: ADC adapter (ESP only): `light_sensor_init()`, `light_sensor_read_mv()`.
  - `ambient_light.c/.h`: one FreeRTOS task (`ambient_light_task`, priority 2, 3 KB stack, not pinned)
    that samples, runs the controller and calls an apply callback only when the level changes.
  `main.c` wires it: `ambient_light_start(display_set_brightness)` right after `display_init()`
  (`main.c` stays the single wiring point; the component has no dependency on `display`).
- **Rationale**: Priority 2 is below `clock_task` (5) and network tasks (3-4), so it cannot delay time or
  network work (FR-010). Static state only; no heap allocation after init (Principle I). An apply callback
  keeps module dependencies one-directional (Principle VI).
- **Alternatives considered**: doing it inside `clock_task` (couples 1 s render cadence to 50 ms sampling);
  putting it inside `display` (display must not own sensors, Principle V/VI).

## R9. Fault handling (scope adjusted from the spec draft)

- **Decision**: A *fault* is an ADC init/calibration-unusable condition or `FAULT_AFTER_FAILS` (20, = 1 s)
  consecutive read errors. On fault: log WARN once, apply `fallback_level` (= existing
  `KRONOS_MATRIX_BRIGHTNESS`), keep retrying every period; after `RECOVER_AFTER_OK` (20) consecutive good
  reads: log INFO once, re-seed the filter, resume. The state machine lives in `brightness_ctrl` so it is
  host-tested.
- **Rationale**: On an ESP32 a fully dark photo resistor (hundreds of kΩ against a 10 kΩ fixed resistor
  gives a few tens of mV) reads the same as an unplugged or floating input, and a saturated reading is
  just "very bright". Voltage plausibility checks would therefore cause false faults. The spec was
  updated to claim only what can be detected; the unplugged case degrades to the minimum level, which
  remains legible.
- **Alternatives considered**: variance/"stuck" detection (false positives in a steadily dark room);
  rail-based faults (see above).

## R10. Configuration and validation

- **Decision**: New `components/ambient_light/Kconfig.projbuild` with a *Kronos Ambient Light* menu,
  visible only when `KRONOS_DISPLAY_LED_MATRIX` is selected. Options (full list in
  [contracts/kconfig.md](./contracts/kconfig.md)): enable flag, min/max level, dark/bright thresholds (mV),
  response time, sensor GPIO, inverted wiring, calibration logging. Cross-field rules that Kconfig ranges
  cannot express without circular references are enforced with `#error` in
  `ambient_light_config.h` (min <= max, dark < bright, sensor GPIO not equal to any `CONFIG_KRONOS_MATRIX_PIN_*`).
  The `min_level` range may reference `KRONOS_AUTO_BRIGHTNESS_MAX` (one-directional, no cycle).
- **Rationale**: Matches how display options are configured today (menuconfig + `sdkconfig.defaults`),
  satisfies FR-005/FR-007 with a clear build-time message.
- **Alternatives considered**: NVS/runtime config (explicitly out of scope).

## R11. Logging and calibration aid

- **Decision**: INFO at start (enabled, pin, min/max, thresholds, inverted, response); WARN/INFO once on
  fault/recovery; DEBUG for each applied level change. Optional Kconfig `KRONOS_LIGHT_CALIBRATION_LOG`
  (default `n`) logs `mv` and level once per second at INFO so the owner can pick thresholds without
  editing code. Tag: `ambient`.
- **Rationale**: Principle VIII plus FR-009/FR-012. Default-off avoids flooding the log.

## R12. Testing

- **Decision**: Add `tests/host/test_brightness_ctrl.c` (Unity) and register
  `components/ambient_light/brightness_ctrl.c` in `tests/host/CMakeLists.txt`. Extend
  `tests/host/test_display_matrix.c` with a `panel_set_brightness` stub and a case for
  `display_set_brightness` forwarding / no-op when init failed. ADC, task and mutex are verified on
  hardware using the [quickstart.md](./quickstart.md) scenarios.
- **Rationale**: Principle IX: configuration validation and mapping must be host-testable.

## R13. Boot behavior

- **Decision**: `ambient_light_start()` takes the first sample synchronously (≤ a few ms) and applies the
  level before returning, immediately after `display_init()`. Brightness during the first few hundred
  milliseconds of boot (before `display_init` returns) is still the fixed `KRONOS_MATRIX_BRIGHTNESS`.
- **Rationale**: The panel driver is created in `display_init()`, so it cannot be dimmed earlier without
  changing the display bring-up. The residual full-brightness flash is far shorter than the "long time"
  the spec's edge case wants to avoid.

## Risks to confirm on hardware

- **R-A (low-level quality)**: with 6-bit colour depth and OE-timing brightness, very low levels may band
  or flicker. Mitigation: the default `min` of 8 is a starting value; if bad, raise `min` or switch the
  adapter to `set_intensity()` (a one-function change inside `panel_hub75.cpp`).
- **R-B (EMI / ADC noise)**: the HUB75 DMA bus is noisy. Mitigation: keep the sensor leads short, add a
  100 nF capacitor from the ADC pin to GND (documented in the wiring section); the EMA covers the rest.
