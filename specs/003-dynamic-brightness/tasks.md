---

description: "Task list for Dynamic Display Brightness from Ambient Light"
---

# Tasks: Dynamic Display Brightness from Ambient Light

**Input**: Design documents from `/specs/003-dynamic-brightness/`

**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/module-interfaces.md, contracts/kconfig.md, quickstart.md

**Tests**: Included. Constitution Principle IX requires host tests for new logic modules; the pure-C `brightness_ctrl` is tested with Unity in `tests/host`. ADC/task behavior is verified on hardware with [quickstart.md](./quickstart.md).

**Organization**: Tasks are grouped by user story so each can be implemented and verified independently.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: US1-US4, mapping to the user stories in spec.md
- Paths are relative to the repository root `D:\Sources\kronos`

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Component skeleton and build wiring

- [X] T001 Create `components/ambient_light/CMakeLists.txt` registering `ambient_light.c`, `light_sensor.c`, `brightness_ctrl.c` with `INCLUDE_DIRS "include"`, `REQUIRES freertos esp_adc log`, and registering no sources when `CONFIG_KRONOS_AUTO_BRIGHTNESS` is unset (follow the `CONFIG_*` handling pattern in `components/display/CMakeLists.txt`, including the CMAKE_BUILD_EARLY_EXPANSION caveat)
- [X] T002 [P] Create `components/ambient_light/Kconfig.projbuild` with the "Kronos Ambient Light" menu (visible only with `KRONOS_DISPLAY_LED_MATRIX`) and every option from `specs/003-dynamic-brightness/contracts/kconfig.md`: `KRONOS_AUTO_BRIGHTNESS`, `_MIN`, `_MAX`, `KRONOS_LIGHT_DARK_MV`, `KRONOS_LIGHT_BRIGHT_MV`, `KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS`, `KRONOS_LIGHT_SENSOR_GPIO` (32..39), `KRONOS_LIGHT_SENSOR_INVERTED`, `KRONOS_LIGHT_CALIBRATION_LOG`, with defaults, ranges and help text
- [X] T003 [P] Create `components/ambient_light/brightness_ctrl.h` with the types and prototypes from `contracts/module-interfaces.md` (`brightness_cfg_t`, `brightness_ctrl_t` struct per data-model.md, `brightness_evt_t`, `brightness_cfg_valid`, `brightness_ctrl_map`, `brightness_ctrl_init`, `brightness_ctrl_update`, `brightness_ctrl_level`); plain C, no ESP-IDF includes, header comment block per constitution
- [X] T004 [P] Create `components/ambient_light/include/ambient_light.h` with `ambient_light_apply_fn` and `ambient_light_start()` documented per `contracts/module-interfaces.md`
- [X] T005 [P] Create `components/ambient_light/light_sensor.h` declaring `light_sensor_init()` and `light_sensor_read_mv()`
- [X] T006 Register `../../components/ambient_light/brightness_ctrl.c`, include dir `../../components/ambient_light`, and `test_brightness_ctrl.c` in `tests/host/CMakeLists.txt`

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: The display brightness path, required by every story

**⚠️ CRITICAL**: No user story can show a result until this phase is complete

- [X] T007 Add `void panel_set_brightness(uint8_t level)` with documentation to `components/display/matrix/panel.h`
- [X] T008 Implement `panel_set_brightness()` in `components/display/matrix/panel_hub75.cpp` using `Hub75Driver::set_brightness()` (clamp 0 to 1, no-op when the driver is null) and update the header comment; initial brightness remains `CONFIG_KRONOS_MATRIX_BRIGHTNESS`
- [X] T009 Declare `void display_set_brightness(uint8_t level)` in `components/display/include/display.h` (update the header's Public list and add `<stdint.h>`)
- [X] T010 [P] Implement `display_set_brightness()` in `components/display/matrix/display_matrix.c` forwarding to `panel_set_brightness()` only when `s_ready`, with a DEBUG log
- [X] T011 [P] Add a no-op `display_set_brightness()` to `components/display/display_oled.c`
- [X] T012 Add a `panel_set_brightness` stub (recording the last level) to `tests/host/test_display_matrix.c` and a test that `display_set_brightness` forwards after a successful init and is a no-op after a failed init (register it in the test's runner)

**Checkpoint**: `display_set_brightness()` works end to end; host tests for the display still pass

---

## Phase 3: User Story 1 - Display dims in a dark room (Priority: P1) 🎯 MVP

**Goal**: The matrix follows the room light between the configured min and max levels.

**Independent Test**: Cover and uncover the sensor; the display dims within seconds and brightens again (quickstart scenarios 1-2).

### Tests for User Story 1

- [X] T013 [P] [US1] Create `tests/host/test_brightness_ctrl.c` (Unity, exposing `void run_brightness_ctrl_tests(void)` like the other test files, and declare and call it in `tests/host/test_main.c`) covering `brightness_ctrl_map()`: `map(<=dark)==min`, `map(>=bright)==max`, always within `[min,max]`, monotonic non-decreasing over 0..3100 mV, no overflow at 0 and 3100, midpoint below the linear midpoint (squared curve)

### Implementation for User Story 1

- [X] T014 [US1] Implement `brightness_ctrl_map()` in `components/ambient_light/brightness_ctrl.c` using the Q16 squared curve from data-model.md; implement `brightness_ctrl_init()`, `brightness_ctrl_level()` and a first version of `brightness_ctrl_update()` that seeds on the first valid sample (level = map(mv), no ramp) and sets `BRIGHTNESS_EVT_LEVEL_CHANGED` when the level changes
- [X] T015 [P] [US1] Implement `components/ambient_light/light_sensor.c`: ADC1 one-shot unit, channel from `adc_oneshot_io_to_channel(CONFIG_KRONOS_LIGHT_SENSOR_GPIO)` (reject non-ADC1 units), `ADC_ATTEN_DB_12`, 12-bit, line-fitting calibration with a linear fallback (`raw * 3100 / 4095`) and one warning, optional inversion (`3100 - mv`) when `CONFIG_KRONOS_LIGHT_SENSOR_INVERTED`, clamp to 0..3100, check every `esp_err_t`
- [X] T016 [US1] Implement `components/ambient_light/ambient_light.c`: build `brightness_cfg_t` from Kconfig (`fallback_level = CONFIG_KRONOS_MATRIX_BRIGHTNESS`), `ambient_light_start()` that validates `apply`, inits the sensor, takes the first sample synchronously and applies the level, then creates `ambient_light_task` (priority 2, 3072-byte stack, not pinned, 50 ms period via `vTaskDelay`) that calls `brightness_ctrl_update()` and invokes `apply` only on `BRIGHTNESS_EVT_LEVEL_CHANGED`; static state only; tag `ambient`; INFO startup line (enabled, GPIO, min/max, thresholds, inverted, response) and DEBUG on each level change
- [X] T017 [US1] Wire it in `main/main.c`: include `ambient_light.h` and, inside `#if CONFIG_KRONOS_AUTO_BRIGHTNESS`, call `ambient_light_start(display_set_brightness)` right after `display_init()` (log an error and continue on failure); update the wiring-order comment; add `ambient_light` to `REQUIRES` in `main/CMakeLists.txt`

**Checkpoint**: Host tests pass; on hardware the display dims and brightens with the room light (functional MVP, filtering still minimal)

---

## Phase 4: User Story 2 - Smooth, flicker-free adjustment (Priority: P2)

**Goal**: No visible flicker, hunting, or abrupt jumps; no lost pixels while brightness changes.

**Independent Test**: Wave a hand over the sensor, hold a borderline light level, leave steady light for 10 minutes (quickstart scenarios 3-4).

### Tests for User Story 2

- [X] T018 [P] [US2] Extend `tests/host/test_brightness_ctrl.c`: a constant input with ±noise for 1000 samples never changes the level after settling; a 1-sample spike changes the level by less than the dead-band or not at all; a sustained step reaches within 2 levels of the target after ~3× the time constant and passes through intermediate levels (no single jump); the input exactly at a threshold does not oscillate; the first valid sample seeds the level directly (dark boot starts dark)

### Implementation for User Story 2

- [X] T019 [US2] Add the integer EMA (`filtered_q8`, `alpha_q8` from `256*50/(response_ms+50)`) and the 2-level dead-band (always allow reaching `min`/`max`) to `brightness_ctrl_update()` in `components/ambient_light/brightness_ctrl.c`; compute `alpha_q8` in `ambient_light.c` from `CONFIG_KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS`
- [X] T020 [P] [US2] Add one static FreeRTOS mutex created in `panel_init()` in `components/display/matrix/panel_hub75.cpp` and take it in `panel_blit_rgb888()`, `panel_clear()` and `panel_set_brightness()` (R7: the driver rewrites OE bits in the same DMA words as pixels); on mutex creation failure return `ESP_ERR_NO_MEM` from `panel_init()`

**Checkpoint**: US1 and US2 both verified; host tests pass

---

## Phase 5: User Story 3 - Tune behavior at build time (Priority: P2)

**Goal**: Owner changes min/max, thresholds, response, pin, orientation or disables the feature, rebuilds, and gets the new behavior; bad configs are rejected.

**Independent Test**: Quickstart scenarios 5-8 and 10.

### Tests for User Story 3

- [X] T021 [P] [US3] Extend `tests/host/test_brightness_ctrl.c` with `brightness_cfg_valid()` cases: valid default config; min > max; min == 0; dark >= bright; bright > 3100; alpha out of 1..256

### Implementation for User Story 3

- [X] T022 [US3] Implement `brightness_cfg_valid()` in `components/ambient_light/brightness_ctrl.c` per data-model.md and have `ambient_light_start()` return `ESP_ERR_INVALID_ARG` (with an error log) if it fails
- [X] T023 [P] [US3] Create `components/ambient_light/ambient_light_config.h` with `#error` checks for min <= max, dark < bright, and sensor GPIO not equal to any `CONFIG_KRONOS_MATRIX_PIN_*` (R1, G1, B1, R2, G2, B2, A, B, C, D, E, LAT, OE, CLK), each with a message naming the symbols; include it from `ambient_light.c`
- [X] T024 [P] [US3] Add the optional per-second calibration log (`CONFIG_KRONOS_LIGHT_CALIBRATION_LOG`: INFO line with mv, filtered mv and level) in `components/ambient_light/ambient_light.c`
- [X] T025 [P] [US3] Verify disabled and OLED builds: with `CONFIG_KRONOS_AUTO_BRIGHTNESS` unset or the OLED backend selected, no ambient_light sources are compiled, `main.c` compiles without references, and the ADC is never touched; fix guards in `components/ambient_light/CMakeLists.txt`, `components/ambient_light/Kconfig.projbuild` and `main/main.c` as needed
- [X] T026 [P] [US3] Add `CONFIG_KRONOS_AUTO_BRIGHTNESS=y` with a comment to `sdkconfig.defaults` (only the enable flag; other options keep Kconfig defaults)

**Checkpoint**: Config changes take effect after a rebuild; invalid values fail the build with a clear message

---

## Phase 6: User Story 4 - Safe behavior when measurement fails (Priority: P3)

**Goal**: ADC init or read failures fall back to the fixed brightness, are logged once, and recover automatically.

**Independent Test**: Host fault-state-machine tests (quickstart scenario 9); on hardware, an unusable input logs one warning and the clock keeps running.

### Tests for User Story 4

- [X] T027 [P] [US4] Extend `tests/host/test_brightness_ctrl.c`: 19 failed reads change nothing; the 20th sets `BRIGHTNESS_EVT_FAULT_ENTERED` once, level = fallback, further failures raise no new event; 20 consecutive good reads raise `BRIGHTNESS_EVT_FAULT_CLEARED`, re-seed the filter and resume tracking; an isolated good read during a fault does not clear it; a failure during recovery resets the good-run counter

### Implementation for User Story 4

- [X] T028 [US4] Add the fault state machine (`bad_run`/`good_run`, `FAULT_AFTER_FAILS` = 20, `RECOVER_AFTER_OK` = 20, fallback level, one-shot events) to `brightness_ctrl_update()` in `components/ambient_light/brightness_ctrl.c`
- [X] T029 [US4] In `components/ambient_light/ambient_light.c`: on `light_sensor_init()` failure apply the fallback level, log WARN, and still start the task so it can retry initialization each second; map `BRIGHTNESS_EVT_FAULT_ENTERED`/`_CLEARED` to a single WARN / INFO log and apply the returned level to the display

**Checkpoint**: All four stories work independently

---

## Phase 7: Polish & Cross-Cutting Concerns

- [X] T030 [P] Document wiring (both divider orientations, GPIO34, optional 100 nF capacitor), the configuration options and the calibration procedure in `docs/RGB-matrix.md` (FR-012); update the `KRONOS_MATRIX_BRIGHTNESS` note there (now the fallback/fixed level)
- [X] T031 [P] Add the ambient light options row to the configuration table in `docs/deployment.md` and a module description (purpose, API, task: priority 2, 3 KB) in `docs/modules.md`; add the component to `docs/architecture.md` if it lists modules
- [X] T032 Run the host tests (`tests\host\run_tests.bat`) and fix any failures
- [X] T033 Build the LED matrix firmware (`idf.py build`) and the OLED build (`idf.py -B build_oled -D SDKCONFIG=sdkconfig.oled build`); review `idf.py size` against the pre-change numbers
- [ ] T034 Run the hardware scenarios in `specs/003-dynamic-brightness/quickstart.md`, including the minimum-level banding check (risk R-A) and noise check (R-B); adjust the default `KRONOS_AUTO_BRIGHTNESS_MIN` or the `panel_hub75.cpp` brightness call if needed

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: no dependencies
- **Foundational (Phase 2)**: needs Setup only for T012 (host CMake); T007-T011 can start right away; blocks all stories
- **US1 (Phase 3)**: needs Phases 1-2. MVP
- **US2 (Phase 4)**: modifies `brightness_ctrl_update()` from US1 (T019 after T014) and `panel_hub75.cpp` from Phase 2 (T020 after T008)
- **US3 (Phase 5)**: T022 after T014; T023-T026 need US1 files to exist
- **US4 (Phase 6)**: T028 after T019 (same function); T029 after T016
- **Polish (Phase 7)**: after all desired stories

### User Story Dependencies

- **US1**: independent after Foundational
- **US2**: builds on US1's controller and the panel adapter; verifiable on its own with the host tests and hardware
- **US3**: validation and docs are independent of US2/US4 logic; can run in parallel with US2 once US1 is done
- **US4**: depends on the controller function from US1/US2

### Within Each Story

- Write the host tests first and confirm they fail, then implement
- Pure logic (`brightness_ctrl.c`) before the task (`ambient_light.c`) before wiring (`main.c`)

### Parallel Opportunities

- Phase 1: T002, T003, T004, T005 together
- Phase 2: T010 and T011 together after T009
- US1: T013 and T015 together; T014 and T015 touch different files
- US2: T018 and T020 together
- US3: T021, T023, T024, T025, T026 together (T022 first for the validity function)
- Polish: T030 and T031 together

## Parallel Example: User Story 1

```text
Task: "T013 [P] [US1] Mapping tests in tests/host/test_brightness_ctrl.c"
Task: "T015 [P] [US1] ADC adapter in components/ambient_light/light_sensor.c"
Then: T014 (controller) → T016 (task) → T017 (main wiring)
```

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Phase 1 Setup, Phase 2 Foundational
2. Phase 3 (US1), then stop and validate on the panel (dim / brighten)
3. The raw-seeded controller already gives usable behavior; expect some visible jitter until US2

### Incremental Delivery

1. Setup + Foundational → display brightness API ready
2. US1 → working auto brightness (MVP)
3. US2 → smooth and race-free
4. US3 → fully configurable and validated, documented defaults
5. US4 → resilient to ADC failures
6. Polish → docs, builds, hardware sign-off

## Notes

- `[P]` tasks touch different files with no incomplete dependencies
- `brightness_ctrl.c` is edited by T014, T019, T022, T028 in sequence; do not parallelize those
- Keep functions small (constitution Principle X) and check every `esp_err_t`
- Do not run builds or hardware flashing as part of a bug-fix style request; T032-T034 are explicit validation tasks for this feature
