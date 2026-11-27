---

description: "Task list for RGB LED Matrix Display with Live Time and Weather"
---

# Tasks: RGB LED Matrix Display with Live Time and Weather

**Input**: Design documents from `/specs/002-rgb-matrix-display/`

**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md

**Tests**: Included. Constitution Principle IX and FR-023 require host-testable formatting, status mapping, payload building, parser and rendering logic. Write each test before its implementation and confirm it fails first.

**Organization**: Grouped by user story (US1–US4) so each story can be implemented and validated independently.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependency on an incomplete task)
- **[Story]**: US1–US4, only on user-story phase tasks
- Host test command (PowerShell): `cd tests\host; .\run_tests.bat`

## Path Conventions

ESP-IDF project: `main/`, `components/<module>/`, `tests/host/`, `tools/`, `docs/` at repository root (see plan.md → Source Code).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Dependency, build-time display selection and configuration

- [X] T001 Add `esphome/esp-hub75: "^0.4.0"` to `components/display/idf_component.yml`, keeping `nopnop2002/ssd1306`; after the first `idf.py reconfigure`, confirm the real Kconfig symbol for HUB75 bit depth (`idf.py menuconfig` → HUB75) and use that exact name in T003, T042 and `sdkconfig.defaults` (confirmed: choice symbol `CONFIG_HUB75_BIT_DEPTH_6=y`, which sets `CONFIG_HUB75_BIT_DEPTH=6`)
- [X] T002 Create `components/display/Kconfig.projbuild` with the display `choice` (`KRONOS_DISPLAY_LED_MATRIX` default / `KRONOS_DISPLAY_OLED`), matrix width/height/rotation/brightness and all panel GPIO options (defaults from research R3, data-model §6)
- [X] T003 Update `sdkconfig.defaults` (`CONFIG_KRONOS_DISPLAY_LED_MATRIX=y`, `CONFIG_HUB75_BIT_DEPTH_6=y`, default pins) and create `sdkconfig.oled` overlay (`CONFIG_KRONOS_DISPLAY_OLED=y`); depends on T001, which fixes the HUB75 bit-depth symbol name

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Display backend split, portable payload, asset pipeline, canvas, font renderer, panel adapter, host-test wiring

**⚠️ CRITICAL**: No user story work can begin until this phase is complete

- [X] T004 Rename `components/display/display.c` to `components/display/display_oled.c` with `git mv`, and in the same change update `components/display/CMakeLists.txt` so the OLED build still compiles (do together with the OLED branch of T006; keep behavior unchanged)
- [X] T005 Create portable `components/display/include/display_payload.h` (legacy OLED fields + new raw fields per data-model §3, no ESP-IDF includes; also defines `display_status_level_t` = GRAY/YELLOW/GREEN); make `components/display/include/display.h` include it and drop the inline struct
- [X] T006 Update `components/display/CMakeLists.txt` (builds on T004). `REQUIRES`/`PRIV_REQUIRES` must not depend on `CONFIG_*` options (ESP-IDF reads requirements before the config is loaded), so call `idf_component_register(INCLUDE_DIRS "include" SRCS ${DISPLAY_SRCS})` without a backend `REQUIRES`, and choose sources by Kconfig: OLED branch = `display_oled.c`; LED matrix branch = `file(GLOB MATRIX_SRCS RELATIVE ${COMPONENT_DIR} CONFIGURE_DEPENDS matrix/*.c matrix/*.cpp matrix/assets/*.c)` + `display_format.c`. Use a glob for the matrix files so later tasks don't edit this file, and guard `display_format.c` with `if(EXISTS ...)` until T017 creates it. After `idf_component_register`, link the backend dependency with `idf_component_optional_requires(PRIVATE nopnop2002__ssd1306)` in the OLED branch or `idf_component_optional_requires(PRIVATE esphome__esp-hub75)` in the LED matrix branch (both are already in the build via `idf_component.yml`). `message(FATAL_ERROR)` if neither backend is selected. After the first `idf.py build`, confirm only the selected backend's component is linked (check the link line or `build\kronos_firmware.map`). If `idf_component_optional_requires` doesn't work, declare both components as unconditional `PRIV_REQUIRES`
- [X] T007 [P] Write `tools/gen_assets.py` per `contracts/asset-pipeline.md` (BDF glyph subsets from research R4 — `4x6` is the full printable ASCII range 0x20–0x7E; 24-bit BMP → top-down RGB888, deterministic output, non-zero exit on missing glyph/bad BMP)
- [X] T008 Run `python tools\gen_assets.py --fonts python_screen_sample\fonts --images python_screen_sample\images --out components\display\matrix\assets` and keep the generated `components/display/matrix/assets/*.c` and `assets.h` in the repo (stage them, don't commit) (depends on T007)
- [X] T009 [P] Create `components/display/matrix/canvas.h` and `canvas.c`: 64×64 RGB888 `canvas_t`, `canvas_fill_rect`, `canvas_draw_rgb888`, all clipped to bounds
- [X] T010 [P] Create `components/display/matrix/font.h` and `font.c`: `matrix_font_t`, UTF-8 decode, `font_draw_utf8`, `font_measure_utf8` (unknown code point skipped, never reads past NUL)
- [X] T011 [P] Create `components/display/matrix/panel.h` and `panel_hub75.cpp` (only file using esp-hub75): `panel_init` (64×64, `STANDARD_TWO_SCAN`, `FM6126A`, `BINARY`, rotation/brightness/pins from Kconfig, single buffer), `panel_blit_rgb888`, `panel_clear`; `extern "C"` interface
- [X] T012 Wire host tests in `tests/host/CMakeLists.txt`: add `components/display/matrix/canvas.c`, `matrix/font.c`, the generated `matrix/assets/*.c` (via `file(GLOB ...)`), and include dirs for `components/display/include`, `components/display/matrix`, `components/display/matrix/assets`, `main`. Test files are registered by the task that creates them (T013, T014, T016, T016a). Sources created later (`display_format.c`, `matrix/layout.c`, `matrix/display_matrix.c`, `main/payload_builder.c`) are added to the host build by their own tasks (T017, T018, T019, T020). Do T012 after T008–T010 and complete it together with T013, because it references their files
- [X] T013 [P] Add `tests/host/test_matrix_render.c` (register it in `tests/host/CMakeLists.txt` and `tests/host/test_main.c`) canvas/font cases: clipping at all edges, `font_draw_utf8` on digits, `+`, `-`, `°`, Cyrillic `ПН ВТ СР ЧТ ПТ СБ ВС`, unknown glyph skipped; asset sanity (18 weather icons with unique codes, 1728 bytes each, `weather_icons[0]` equals `python_screen_sample/images/01d.bmp` pixels)

**Checkpoint**: Foundation ready — user stories can begin

---

## Phase 3: User Story 1 — Live Date, Weekday and Time on the LED Matrix (Priority: P1) 🎯 MVP

**Goal**: Panel starts correctly and shows the reference layout with live date, weekday, `HH:MM` and `:SS`, dash placeholders before first sync.

**Independent Test**: Quickstart V4 and V5 — panel lights up with correct orientation/colors, time/date match a reference clock, placeholders before sync, clock keeps running when Wi-Fi drops.

### Tests for User Story 1 ⚠️ (write first, must fail)

- [X] T014 [P] [US1] Add `tests/host/test_display_format.c` (register it in `tests/host/CMakeLists.txt` and `test_main.c`) for date/weekday/time/seconds: normal values, midnight, all 7 weekdays, invalid `tm` fields, `valid=false` placeholders (`--.--.----`, `--`, `--:--`, `:--`), tiny buffers stay NUL-terminated
- [X] T015 [P] [US1] Add layout cases to `tests/host/test_matrix_render.c`: static lines at y=12/27/55 with correct widths and colors; date/weekday/time/seconds drawn at reference positions (exact field rectangles). Render the sample payload (`20.11.2026`, `ПТ`, `20:55:43`, `+10°`, icon `02d`, green `synced`) and save a BMP for human review; a difference from `python_screen_sample/main_screen.bmp` is reported, not a test failure (final fidelity is judged visually on the real panel, see T022)
- [X] T016 [P] [US1] Add `tests/host/test_payload_builder.c` (register it in `tests/host/CMakeLists.txt` and `test_main.c`) time cases: synced → `time_valid=true` and copied `tm`; not synced → `time_valid=false`

### Implementation for User Story 1

- [X] T017 [P] [US1] Create `components/display/include/display_format.h` and `components/display/display_format.c` with `display_format_date/weekday/time_hm/time_sec` (Cyrillic UTF-8 weekday table indexed by `tm_wday`, no locale); add `display_format.c` to `tests/host/CMakeLists.txt` and to the matrix branch of `components/display/CMakeLists.txt` if T006 guarded it
- [X] T018 [US1] Create `components/display/matrix/layout.h` and `layout.c`: named constants for reference layout (data-model §4), `layout_init` (clear + static lines), per-field cache, `layout_render` for date/weekday/time_hm/time_sec returning dirty rectangles; add `matrix/layout.c` to `tests/host/CMakeLists.txt` (depends on T009, T010, T017)
- [X] T019 [US1] Create `components/display/matrix/display_matrix.c`: `display_init` (panel init, layout init, boot message), `display_render` (layout_render + `panel_blit_rgb888` per dirty rect, no allocation, no blocking), `display_show_message` (4×6 font, wrap at 16 chars, forces full redraw next render); log init result and errors. `display_init` returns an error without aborting; on failure set an internal `s_ready=false`, log ERROR, and make `display_render` and `display_show_message` no-ops. Log `esp_timer_get_time()` at `display_init` start and after the first full render (SC-001 timing). Add `display_matrix.c` to `tests/host/CMakeLists.txt`; keep ESP-only calls (`heap_caps_*`, `esp_timer`, `esp_log`) behind `#ifdef ESP_PLATFORM` or `host_stubs.h` so the file compiles on the host (depends on T011, T018)
- [X] T016a [US1] Add `tests/host/test_display_matrix.c` (register it in `tests/host/CMakeLists.txt` and `test_main.c`) with a stub `panel_init` returning `ESP_FAIL`: `display_init` returns an error without aborting, and `display_render`/`display_show_message` afterwards do not crash (SC-008, spec edge case "panel absent"). Run after T019
- [X] T020 [P] [US1] Create `main/payload_builder.h` and `main/payload_builder.c` with `build_display_payload(const app_state_t *, display_payload_t *)`. Move the existing inline logic from `clock_task` unchanged for the OLED fields (`time_str`, `date_str`, `weather_summary`, `forecast`, `weather_stale`, `status` via `build_status_string`) and fill `time_valid` and `local_time`. Add the file to `main/CMakeLists.txt` and `tests/host/CMakeLists.txt`
- [X] T021 [US1] Update `main/main.c` `clock_task` to call `build_display_payload()` instead of inline formatting (keep 5 ms state-read timeout and 1 s cadence)
- [X] T021a [US1] In `main/main.c`, replace `error_handler_fatal` on `display_init` failure with `ESP_LOGE` and continue, so clock, Wi-Fi, NTP and weather keep running without a display (SC-008)
- [ ] T022 [US1] Hardware bring-up and validation per quickstart V4/V5 on the real panel (wiring table from research R3); compare the ESP32 panel side by side with the working Raspberry Pi panel, record differences and adjust position constants in `layout.c` if needed; confirm the boot message appears within 2 s and the full layout within 5 s of power-on (SC-001, from the timing log); record findings in `docs/RGB-matrix.md`

**Checkpoint**: US1 complete — live clock on the LED matrix (MVP)

---

## Phase 4: User Story 2 — Live Temperature and Weather Icon (Priority: P2)

**Goal**: Current temperature and OpenWeather icon (`<code>.bmp` equivalent) shown, with stale (dim gray) and unavailable (`--°`, no icon) states.

**Independent Test**: Quickstart V6 — temperature and icon match openweathermap.org; icon changes when code changes; stale dims; unknown code → blank icon + warning.

### Tests for User Story 2 ⚠️

- [X] T023 [P] [US2] Add icon cases to `tests/host/test_weather_parser.c`: `"01d"`, `"50n"`, `"99x"`, over-long/path-like string → `""`, missing icon → `""`, numeric icon → `""` (parse still succeeds); failed parse leaves previous icon code untouched
- [X] T024 [P] [US2] Extend `tests/host/test_display_format.c`: temperature `+25°`, `+5°`, `-7°`, `0°`, `-0.4` → `0°`, `+0.5` → `+1°`, `-0.5` → `-1°`, |t|>99 and NaN → `--°`, `valid=false` → `--°`; `display_icon_index` for all 18 valid codes, empty, NULL, wrong suffix, wrong length, `"../x"`
- [X] T025 [P] [US2] Extend `tests/host/test_matrix_render.c`: temperature right-aligned to the reference right edge and field cleared on change; stale draws `0x666666` vs fresh `0xFFFFFF`; unavailable draws `--°` and blank icon area; icon change replaces pixels without touching time fields
- [X] T026 [P] [US2] Extend `tests/host/test_payload_builder.c`: FRESH/STALE/UNAVAILABLE → `weather_state`, temperature and `icon_code` copied

### Implementation for User Story 2

- [X] T027 [US2] Add `WEATHER_ICON_CODE_LEN` and `char current_icon_code[WEATHER_ICON_CODE_LEN]` to `weather_data_t` in `components/app_state/include/app_state.h` (unblocks T023, T028, T031)
- [X] T028 [US2] Parse `current.weather[0].icon` in `components/weather_service/weather_parser.c` per `contracts/weather-icon.md` (tolerant: invalid/missing → `""` + warning, never rejects the response)
- [X] T029 [P] [US2] Add `display_format_temperature` and `display_icon_index` (18-code whitelist) to `components/display/display_format.c` / `display_format.h`
- [X] T030 [US2] Extend `components/display/matrix/layout.c`: temperature field (10×20, right-aligned, fresh white / stale dim gray / unavailable `--°`) and weather icon field at (1,30) from `weather_icons[]`; unknown/empty code or unavailable → blank icon area (depends on T029)
- [X] T031 [US2] Extend `main/payload_builder.c` with temperature, `weather_state` and `icon_code` mapping (depends on T027)
- [X] T032 [US2] Log icon changes (INFO, on change only) and unknown icon codes (WARN, once per distinct value) in `components/display/matrix/layout.c`
- [ ] T033 [US2] Hardware validation per quickstart V6, including blocked-API stale and cold-start unavailable cases

**Checkpoint**: US1 + US2 work independently and together

---

## Phase 5: User Story 3 — Live Sync Status Indicator (Priority: P3)

**Goal**: Status icon (gray/yellow/green) and label (`no sync`, `no wifi`, `no wx`, `stale`, `synced`) driven by shared state.

**Independent Test**: Quickstart V7 — indicator follows boot → synced → Wi-Fi off → weather stale/unavailable → restored within 1 s.

### Tests for User Story 3 ⚠️

- [X] T034 [P] [US3] Extend `tests/host/test_status_builder.c` for `build_status_indicator`: each of the 5 rows of data-model §2, priority order (e.g. not synced + Wi-Fi down → gray `no sync`; Wi-Fi down + weather stale → `no wifi`), label ≤ 8 chars, `WIFI_STATE_CONNECTING` after sync counts as `no wifi`
- [X] T035 [P] [US3] Extend `tests/host/test_matrix_render.c`: status icon at (2,58) per level and label at (8,60) in `0x666666`; only changed status redraws; long label clipped to its area

### Implementation for User Story 3

- [X] T036 [US3] Add `status_indicator_t` and `build_status_indicator()` to `main/status_builder.h` / `main/status_builder.c` using `display_status_level_t` from `display_payload.h`; keep `build_status_string()` unchanged for the OLED backend
- [X] T037 [US3] Extend `components/display/matrix/layout.c`: status icon from `status_icons[]` (indexed by `display_status_level_t`) and label field; log status changes at INFO (on change only)
- [X] T038 [US3] Extend `main/payload_builder.c` to fill `status_level` and `status_label` via `build_status_indicator()` (depends on T036)
- [ ] T039 [US3] Hardware validation per quickstart V7 (transition timing ≤ 1 s)

**Checkpoint**: US1–US3 work independently and together

---

## Phase 6: User Story 4 — Stable, Flicker-Free, Non-Blocking Rendering (Priority: P4)

**Goal**: Only changed fields redraw; panel stays steady under Wi-Fi/TLS load; memory budget verified.

**Independent Test**: Quickstart V8, V9 and V9b — memory gate passes, a 1-hour soak shows no flicker, frozen seconds or reboot, and a 24-hour run keeps the time within 1 s of a reference clock.

- [X] T040 [P] [US4] Add host tests in `tests/host/test_matrix_render.c`: identical consecutive payloads → 0 dirty rectangles; only seconds changing → exactly one dirty rectangle limited to the seconds field; after `display_show_message` the next render redraws the full layout
- [X] T041 [P] [US4] In `components/display/matrix/display_matrix.c`, log `heap_caps_get_free_size(MALLOC_CAP_INTERNAL)` and the largest free block right after `panel_init` (INFO, matching the `LED matrix initialised ...` line in `contracts/display-api.md`), and once after the first successful weather fetch in `components/weather_service/weather_service.c`. Wrap the heap logging in `#ifdef ESP_PLATFORM` so the host build is unaffected
- [ ] T042 [US4] Run memory gate per quickstart V8 (weather HTTPS succeeds, largest free block ≥ 60 KB after init); if it fails, lower the bit depth (`CONFIG_HUB75_BIT_DEPTH_5` instead of `_6` in `sdkconfig.defaults`) and re-run
- [ ] T043 [US4] 1-hour soak per quickstart V9 with two forced Wi-Fi drops; record results in `docs/RGB-matrix.md`
- [ ] T043a [US4] 24-hour unattended run per quickstart V9b (SC-002): at start and end compare the displayed time with a reference clock, check the serial log for NTP re-syncs and no reboot; record results in `docs/RGB-matrix.md`
- [ ] T044 [US4] Only if V4 shows a dark/dim panel: add GPIO bit-bang `panel_pre_init()` porting the sample's `c12`/`c13` sequences to `components/display/matrix/panel_hub75.cpp` and call it before the driver starts (research R1 fallback); otherwise mark N/A

**Checkpoint**: All user stories complete

---

## Phase 7: Polish & Cross-Cutting Concerns

- [X] T045 [P] Update `docs/RGB-matrix.md`: ESP32 GPIO column, correction that ribbon "LE" is address line E, level-shifting and 5 V supply notes
- [X] T046 [P] Update `docs/architecture.md`, `docs/modules.md` (display backends, payload builder, new files and logging) and `docs/testing.md` (new host suites)
- [X] T047 [P] Update `docs/deployment.md`: Kconfig display selection, pin configuration, asset regeneration, `sdkconfig.oled` build
- [X] T048 [P] Amend `.specify/memory/constitution.md` Technology Stack → Display to name the LED matrix as a supported display (PATCH v1.0.1, sync-impact comment)
- [X] T049 Verify OLED backend still builds and behaves as the MVP: `idf.py -B build_oled -D SDKCONFIG=build_oled\sdkconfig -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.oled" build`, then confirm `CONFIG_KRONOS_DISPLAY_OLED=y` in `build_oled\sdkconfig` (quickstart V10, FR-018)
- [X] T050 Run `idf.py size` and confirm app fits the 1.75 MB OTA slot; record the figures in `docs/deployment.md`
- [X] T051 review: no hardcoded date/weekday/time/temperature/icon/status values in `components/display/` (SC-007); functions ≤ 50 lines; all `esp_err_t` checked; no file > 500 lines except generated assets; every new header has a block comment (purpose, public API, tasks created)
- [ ] T052 Run the full `quickstart.md` validation (V1–V10, including V9b) and fix any gaps

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (1)** → **Foundational (2)** → User Stories (3–6) → **Polish (7)**
- US1 is the MVP and the base for the others (it creates `layout.c`, `display_matrix.c`, `payload_builder.c`)
- US2, US3 extend files created in US1 (`layout.c`, `payload_builder.c`) so they run sequentially after US1; their tests, parser/state changes (T023, T027, T028) and status builder (T036) can be done in parallel with US1
- US4 depends on US1–US3 rendering being in place (dirty-rect and memory verification)

### Task-level Dependencies

- T004 → T005 → T006 (T004 and T006's OLED branch land together so the OLED build never breaks); T007 → T008; T008 required by T012, T013, T018; T012 follows T008–T010 and is completed with T013
- T009, T010 → T018; T011 → T019; T017 → T018; T018 → T019 → T022
- T020 → T021 → T021a; T019 → T016a; T043 → T043a; T027 → T031; T029 → T030; T036 → T038
- T012 no longer references sources created later; each of T017, T018, T019, T020 adds its own source to the host build
- Until US1 is complete the default (LED matrix) firmware build is not expected to succeed. Verify early work with the host tests (T013) and the OLED build (T049)
- T038 is the last edit to `payload_builder.c`; T031 precedes it; T020 precedes T031
- T030, T032, T037 all edit `layout.c`: do in order T030 → T032 → T037

### Parallel Opportunities

- Setup: T001 and T002 in parallel; T003 after T001
- Foundational: T007, T009, T010, T011 in parallel after T006; T013 after T008–T010
- US1 tests T014, T015, T016 together; T017 and T020 together
- US2 tests T023–T026 together; T027/T028 (parser/state) alongside T029
- US3 tests T034, T035 together
- Polish docs T045–T048 together

### Parallel Example: Foundational

```powershell
# Independent files, can be worked on at the same time:
# T007 tools\gen_assets.py
# T009 components\display\matrix\canvas.c
# T010 components\display\matrix\font.c
# T011 components\display\matrix\panel_hub75.cpp
```

---

## Implementation Strategy

### MVP First (User Story 1)

1. Phase 1 Setup, Phase 2 Foundational
2. Phase 3 (US1) → run host tests, then hardware bring-up T022
3. **STOP and VALIDATE**: live date/weekday/time on the panel; demo

### Incremental Delivery

1. + US2 (temperature and icon) → validate V6
2. + US3 (status indicator) → validate V7
3. + US4 (stability and memory gate) → validate V8/V9
4. Polish: docs, constitution PATCH, OLED build check, size check

### Notes

- Hardware tasks (T022, T033, T039, T042, T043, T043a) require the panel and a 5 V supply; all other tasks are verifiable on the host
- Commit after each task or logical group; confirm host tests fail before implementing, pass after
