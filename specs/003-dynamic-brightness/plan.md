# Implementation Plan: Dynamic Display Brightness from Ambient Light

**Branch**: `003-dynamic-brightness` | **Date**: 2026-12-15 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `/specs/003-dynamic-brightness/spec.md`

## Summary

A photo resistor in a voltage divider feeds an ESP32 ADC1 pin (default GPIO34). A new low-priority
`ambient_light` component samples it every 50 ms, smooths it with an integer moving average, maps the
filtered voltage to a brightness between a configurable minimum and maximum (squared curve between
configurable "dark" and "bright" thresholds), and applies the level to the HUB75 panel through a new
`display_set_brightness()` API. Everything (min/max, thresholds, response time, pin, wiring orientation,
on/off) is set at compile time in Kconfig. The mapping, filtering, dead-band and fault state machine are pure
C so they run in the host Unity tests. Brightness is applied under a mutex shared with pixel drawing because
the driver rewrites OE bits in the same DMA words that pixels use. When the sensor measurement fails, the
display falls back to the existing fixed brightness. See [research.md](./research.md) for all decisions.

## Technical Context

**Language/Version**: C17 for all logic; the existing single C++17 file `panel_hub75.cpp` gains one function

**Primary Dependencies**: ESP-IDF v5.5 (`esp_adc` one-shot driver + line-fitting calibration, FreeRTOS,
`esp_log`); existing `esphome/esp-hub75` (`Hub75Driver::set_brightness`). No new external dependencies.

**Storage**: N/A (compile-time configuration only; no NVS)

**Testing**: Unity host tests in `tests/host` (new `test_brightness_ctrl.c`; extended `test_display_matrix.c`);
on-device scenarios in [quickstart.md](./quickstart.md)

**Target Platform**: ESP32-WROOM-32 + 64x64 HUB75 panel (LED matrix backend); inactive on the OLED backend

**Project Type**: Embedded firmware (ESP-IDF component-based project)

**Performance Goals**: sample period 50 ms; brightness follows a light step within ~3 s at the default
response time (SC-001 ≤ 5 s); no visible flicker at steady light (SC-002)

**Constraints**: no heap allocation after init; sensor task priority 2 (below clock 5 and network 3-4); each
level change holds the panel mutex for well under 1 ms; 3 KB task stack; < 2 KB flash for logic plus the ADC
driver already in ESP-IDF

**Scale/Scope**: one sensor, one panel, ~400 lines of new C, 1 Kconfig menu, 3 doc updates

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Verified against Kronos Constitution v1.0.1.

- [x] **I. Embedded-First**: static state only; one 3 KB task at low priority; ADC one-shot polling, no
  blocking beyond `vTaskDelay`; no new library.
- [x] **II. Reliable Timekeeping**: not affected; the task cannot preempt `clock_task` (priority 2 vs 5).
- [x] **III. Weather API**: not affected.
- [x] **IV. Wi-Fi & Network**: no network I/O; ADC1 only (ADC2 is excluded because it conflicts with Wi-Fi).
- [x] **V. Display Abstraction**: only `display`/`panel_hub75.cpp` touch the panel; `ambient_light` reaches it
  through a callback to `display_set_brightness()`. The OLED backend gets a no-op.
- [x] **VI. Module Boundaries**: new component `ambient_light` (additional to the mandatory list),
  minimal public header, no dependency on `display`; `main.c` is the sole wiring point; no cycles.
- [x] **VII. Security**: no network, no secrets.
- [x] **VIII. Observability**: tag `ambient`; INFO at start, WARN/INFO on fault/recovery, DEBUG per level
  change, optional per-second calibration log.
- [x] **IX. Testability**: mapping/filter/fault logic in `brightness_ctrl.c` has no ESP-IDF includes and is
  host-tested; ADC adapter is a thin ESP-only file.
- [x] **X. C/C++ Style**: all `esp_err_t` checked; constants named; functions kept small; `ambient_light_`
  / `light_sensor_` / `brightness_ctrl_` prefixes.
- [x] **XI. User Experience**: the clock stays visible in every state; minimum level is never 0; fault
  fallback is the existing readable fixed brightness.
- [x] **XII. Extensibility**: no OTA impact; one configurable behavior per spec, no speculative curve
  selection or runtime config. The inverted-wiring flag is justified by the unspecified divider orientation.

**Post-design re-check**: still passes. The only addition beyond the spec is a mutex in the panel adapter
(R7), justified by a real race in the driver and costing one static semaphore.

## Project Structure

### Documentation (this feature)

```text
specs/003-dynamic-brightness/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/
│   ├── module-interfaces.md
│   └── kconfig.md
├── checklists/requirements.md
└── tasks.md             # Phase 2 output (/speckit.tasks - NOT created by /speckit.plan)
```

### Source Code (repository root)

```text
components/
├── ambient_light/                      # NEW
│   ├── CMakeLists.txt                  # registers sources only if CONFIG_KRONOS_AUTO_BRIGHTNESS
│   ├── Kconfig.projbuild               # "Kronos Ambient Light" menu
│   ├── include/ambient_light.h         # public API (ambient_light_start)
│   ├── ambient_light.c                 # task, Kconfig → brightness_cfg_t, logging
│   ├── ambient_light_config.h          # #error validation of Kconfig values
│   ├── brightness_ctrl.c/.h            # pure logic (host-tested)
│   └── light_sensor.c/.h               # ADC1 one-shot + calibration, inversion
└── display/
    ├── include/display.h               # + display_set_brightness()
    ├── display_oled.c                  # + no-op display_set_brightness()
    └── matrix/
        ├── display_matrix.c            # + display_set_brightness() → panel_set_brightness()
        ├── panel.h                     # + panel_set_brightness()
        └── panel_hub75.cpp             # + mutex around blit/clear/brightness

main/
├── main.c                              # call ambient_light_start(display_set_brightness) after display_init()
└── CMakeLists.txt                      # REQUIRES ambient_light

tests/host/
├── CMakeLists.txt                      # + brightness_ctrl.c, test_brightness_ctrl.c
├── test_brightness_ctrl.c              # NEW
└── test_display_matrix.c               # + panel_set_brightness stub and forwarding test

docs/
├── RGB-matrix.md                       # wiring, pin, calibration procedure (FR-012)
├── deployment.md                       # config table row for ambient light options
└── modules.md                          # ambient_light module description

sdkconfig.defaults                      # optional: documented defaults (CONFIG_KRONOS_AUTO_BRIGHTNESS=y)
```

**Structure Decision**: One new self-contained ESP-IDF component, following the existing "component per
concern" layout. Hardware access to the panel stays in `display`; the ADC lives in `ambient_light`. The
pure-logic file is separate so the host test project compiles it without ESP-IDF headers, the same way
`weather_parser.c` and `time_format.c` are handled.

## Complexity Tracking

No constitution violations to justify.
