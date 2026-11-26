# Implementation Plan: RGB LED Matrix Display with Live Time and Weather

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/002-rgb-matrix-display/spec.md`

## Summary

Add a second display backend to the existing `display` component that drives the 64×64 P3.0
HUB75 RGB LED matrix from the ESP32 and renders the reference layout from
`python_screen_sample/code.py` with live data: date, Cyrillic weekday, `HH:MM` + `:SS`,
rounded temperature, OpenWeather icon chosen by icon code, and a gray/yellow/green sync
status. The backend is selected at build time (Kconfig); the OLED backend stays unchanged.

Technical approach (details in [research.md](research.md)):

- **Panel driver**: `esphome/esp-hub75` (native ESP-IDF, ESP32 I2S DMA, built-in `FM6126A`
  shift-driver init that replaces the sample's `c12`/`c13` start-up sequence, 180° rotation,
  6-bit depth). Wrapped by one thin C++ adapter exposing a C API.
- **Rendering**: a pure-C 64×64 RGB888 canvas + field renderer (host-testable; exact tests for
  lines and field rectangles, plus a rendered-sample BMP for visual comparison with the
  Raspberry Pi panel). Only changed fields are recomposed
  and pushed to the panel as dirty rectangles.
- **Assets**: the sample's BDF fonts and BMP icons are converted at development time by
  `tools/gen_assets.py` into committed `const` C arrays (no SD card, no filesystem, no
  partition change). Icon lookup key is the OpenWeather icon code (`01d` ↔ `01d.bmp`).
- **Data**: `weather_data_t` gains `current_icon_code`; `weather_parser.c` fills it from
  `current.weather[0].icon`; a new host-testable `payload_builder` in `main/` turns
  `app_state_t` into the display payload; `status_builder` gains the gray/yellow/green
  indicator mapping from FR-014.

## Technical Context

**Language/Version**: C17 (all logic); C++17 only for the single `esp-hub75` adapter file
(third-party C++ API); ESP-IDF 5.5.0 (pinned in `dependencies.lock`), target `esp32`

**Primary Dependencies**: `esphome/esp-hub75` ^0.4.0 (new, via IDF component manager; MIT);
existing `espressif/cjson`, `nopnop2002/ssd1306` (OLED backend, unchanged); no graphics
framework (LVGL/Adafruit-GFX rejected — see research.md R4)

**Storage**: Fonts and icons as `const` data in app flash (≈35 KB icons + ≈20–40 KB glyph
tables, estimate); no SPIFFS/SD; NVS unchanged

**Testing**: Unity host tests (existing `tests/host` CMake project): display formatting,
icon-code validation/lookup, status mapping, payload building, weather-parser icon field,
canvas/text renderer and a rendered-sample BMP saved for visual review; on-device smoke test per
[quickstart.md](quickstart.md)

**Target Platform**: ESP32-WROOM-32 + 64×64 P3.0 HUB75 panel (FM6126A-class driver chips,
1/32 scan, 5 address lines), 5 V panel supply separate from the ESP32

**Project Type**: Embedded firmware (single device, continuous operation)

**Performance Goals**: Seconds field advances every second with no visible flicker; full
layout rendered ≤ 5 s after power-on (SC-001); a field update touches only its dirty
rectangle; panel refresh is DMA-driven and independent of any task

**Constraints**: Internal SRAM ≈ 57 KB single-buffer DMA (8-bit; less at 6-bit, to be
measured) + 12 KB canvas; DMA buffers allocated in `display_init()` before Wi-Fi/TLS to avoid
fragmentation; HTTPS weather fetch must keep ≥ 60 KB largest free block (to be measured);
no dynamic allocation in the render path; ≤ 500 lines per hand-written file

**Scale/Scope**: One panel, one screen layout, 18 weather icons + 3 status icons + 5 fonts

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Kronos Constitution v1.0.0 — status after Phase 1 design:

- [x] **I. Embedded-First** — Assets are `const` flash data; canvas is static (12 KB);
  panel DMA buffer allocated once at init; DMA refresh needs no task; memory budget gate
  recorded in research.md R8 and verified via heap logging (quickstart V8). Only one new
  dependency, evaluated for footprint.
- [x] **II. Reliable Timekeeping** — No change to SNTP/RTC. Display shows dash placeholders
  until `time_state == TIME_STATE_SYNCED` (FR-007) and keeps ticking from the system clock
  while offline.
- [x] **III. Weather API** — Only `weather_service`/`weather_parser` change (adds icon code
  parse). Fresh / stale (dim gray) / unavailable (`--°`, no icon) are visually distinct
  (FR-012).
- [x] **IV. Wi-Fi & Network Resilience** — No new network code. Panel refresh is hardware
  DMA; `clock_task` renders with the existing 5 ms state-read timeout, never blocking on
  network tasks.
- [x] **V. Display Abstraction** — All pixel/driver code stays in `display`; `display.h`
  API (`display_init/render/show_message`) is unchanged for callers; backend chosen by
  Kconfig. Display never reads `app_state` or fetches data; it receives
  `display_payload_t`.
- [x] **VI. Module Boundaries** — `display` still depends only on its driver; payload
  building lives in `main` (sole wiring point, as today). Display sources are split into
  small files (`canvas`, `font`, `layout`, `panel_hub75`, `display_format`, `display_matrix`).
- [x] **VII. Security** — No new credentials or network endpoints; `secrets.h` untouched.
  (Note: local `main/secrets.h` contains real-looking credentials — gitignored, but rotate
  if ever shared.)
- [x] **VIII. Observability** — Logs for panel init (pins, size, rotation, free heap),
  icon changes, status changes, unknown icon code, asset/driver failures (tag `display`).
- [x] **IX. Testability** — Formatting, icon lookup, status mapping, payload building,
  canvas/text rendering and layout are pure C with no ESP deps; only
  `panel_hub75.cpp` touches hardware.
- [x] **X. C/C++ Style** — `esp_err_t` checked in init paths; field positions/colors are
  named constants in `layout.c`; functions ≤ 50 lines target. Generated asset files are
  exempt from line limits (see Complexity Tracking).
- [x] **XI. User Experience** — Boot message screen within 2 s via `display_show_message`;
  time always visible; stale/unavailable/not-synced states all distinct (FR-007/012/014).
- [x] **XII. Extensibility** — Backend selected by a Kconfig choice and a small panel
  adapter interface; no speculative abstractions. OTA partitions untouched.

**Post-design re-check**: unchanged — all gates pass. One governance follow-up: amend the
constitution's *Technology Stack → Display* line (PATCH, v1.0.1) to name the LED matrix as a
supported reference display (spec Assumption; not a principle change).

## Project Structure

### Documentation (this feature)

```text
specs/002-rgb-matrix-display/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/
│   ├── display-api.md       # display / payload / format / panel-adapter C contracts
│   ├── weather-icon.md      # weather parser + shared-state icon-code contract
│   └── asset-pipeline.md    # BDF/BMP → C generator contract
├── checklists/requirements.md
└── tasks.md             # Phase 2 output (/speckit.tasks — NOT created by /speckit.plan)
```

### Source Code (repository root)

```text
components/
├── display/
│   ├── CMakeLists.txt              # CHANGED: backend chosen by Kconfig; common + backend sources
│   ├── Kconfig.projbuild           # NEW: display backend choice + panel pins/brightness
│   ├── idf_component.yml           # CHANGED: add esphome/esp-hub75
│   ├── include/
│   │   ├── display.h               # CHANGED: payload moved out; API unchanged
│   │   ├── display_payload.h       # NEW: portable payload + enums (no ESP headers)
│   │   └── display_format.h        # NEW: pure formatting/lookup functions
│   ├── display_format.c            # NEW: date/weekday/time/temp text, icon-code → icon index
│   ├── display_oled.c              # RENAMED from display.c; OLED backend (behavior unchanged)
│   └── matrix/                     # NEW: LED matrix backend (compiled only when selected)
│       ├── display_matrix.c        # display_init/render/show_message for the matrix
│       ├── layout.c / layout.h     # reference layout constants + per-field dirty rendering
│       ├── canvas.c / canvas.h     # 64×64 RGB888 canvas, rect fill, blit, dirty tracking
│       ├── font.c / font.h         # UTF-8 decode + bitmap glyph drawing
│       ├── panel.h                 # C interface to the panel (init, blit rect, rotation)
│       ├── panel_hub75.cpp         # ONLY file using esp-hub75 (extern "C" implementation)
│       └── assets/                 # GENERATED by tools/gen_assets.py (committed)
│           ├── font_4x6.c, font_6x9.c, font_6x12.c, font_9x18b.c, font_10x20.c
│           ├── icons_weather.c, icons_status.c
│           └── assets.h
├── app_state/include/app_state.h   # CHANGED: weather_data_t.current_icon_code
└── weather_service/weather_parser.c # CHANGED: parse current.weather[0].icon

main/
├── main.c                          # CHANGED: clock_task uses build_display_payload()
├── payload_builder.c / .h          # NEW: app_state_t → display_payload_t (host-testable)
└── status_builder.c / .h           # CHANGED: build_status_indicator() (gray/yellow/green + label)

tools/
└── gen_assets.py                   # NEW: dev-time generator (BDF subset + BMP → C arrays)

tests/host/
├── CMakeLists.txt                  # CHANGED: new sources and tests
├── test_display_format.c           # NEW
├── test_status_builder.c           # CHANGED: indicator mapping
├── test_weather_parser.c           # CHANGED: icon code cases
├── test_payload_builder.c          # NEW
└── test_matrix_render.c            # NEW: canvas/font/layout + rendered-sample BMP for review + panel-init failure stub

docs/                               # CHANGED: architecture.md, modules.md, deployment.md, RGB-matrix.md, testing.md
sdkconfig.defaults                  # CHANGED: select LED matrix backend + default pins/bit depth
sdkconfig.oled                      # NEW: overlay selecting the OLED backend (CONFIG_KRONOS_DISPLAY_OLED=y)
```

**Structure Decision**: Keep the single ESP-IDF project and the seven constitution-mandated
components. The LED matrix is a second backend inside `display`, not a new component, so
`main.c` and every business module keep the same `display_*` API (FR-018). Pure logic
(format, canvas, font, layout) is separated from the one hardware adapter so it compiles in
`tests/host`.

## Complexity Tracking

| Violation | Why Needed | Simpler Alternative Rejected Because |
|-----------|------------|-------------------------------------|
| Generated asset `.c` files may exceed 500 lines | 5 fonts + 21 bitmaps must live in flash as data | Hand-splitting generated tables adds no readability; one file per font/icon-set, flagged "GENERATED — do not edit", regenerated by script |
| One C++ source file (`panel_hub75.cpp`) in a C project | `esp-hub75` exposes only a C++ class API | Writing an own I2S HUB75 driver is far higher risk and cost; the C++ is confined behind `panel.h` (C interface) |
