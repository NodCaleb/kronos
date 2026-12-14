# Feature Specification: RGB LED Matrix Display with Live Time and Weather

**Feature Branch**: `002-rgb-matrix-display`

**Created**: 2026-11-24

**Status**: Draft

**Input**: User description: "Connect LED display to show time and weather information. `python_screen_sample` contains working Raspberry Pi Pico code, icons, libraries and assets for the LED screen; assume the same libraries and algorithms are used to connect this LED display to the ESP32 controller. The sample hardcodes date, weekday, time, temperature, weather icon and sync status; these must be updated dynamically. Weather data from OpenWeather contains an icon code, and the icon files have the same names with a `.bmp` extension."

---

## Clarifications

### Session 2026-11-26

- Q: How is the display chosen? → A: Build-time selection; exactly one display (LED matrix or OLED) is compiled in and active per build
- Q: Status indicator mapping? → A: Priority order — gray `no sync` (not yet synced) > yellow `no wifi` > yellow `no wx` > yellow `stale` > green `synced`
- Q (user amendment 2026-11-26): Which icon before first sync? → A: Gray status icon (`status_gray.bmp`) replaces red for the not-synced state
- Q: How does stale weather look? → A: Temperature in dim gray with last-known icon; unavailable shows `--°` and no icon
- Q: What do time fields show before first sync? → A: Dash placeholders in normal positions (`--.--.----`, `--`, `--:--`, `:--`)
- Q: Fallback when icon code is unknown/invalid? → A: Blank icon area plus logged warning (no fallback asset)

---

## User Scenarios & Testing *(mandatory)*

### User Story 1 — Live Date, Weekday and Time on the LED Matrix (Priority: P1)

As a user, I want the 64×64 LED matrix to light up and show the current date, weekday and
time (with seconds) in the reference layout, so that the clock is readable from across a room.

**Why this priority**: Without a working panel and correct time fields there is no product.
This story also proves the panel can be driven from the ESP32 at all (panel start-up, colors,
orientation, brightness stability), which every other story depends on.

**Independent Test**: Power the device with the LED panel connected and valid Wi-Fi/NTP
configuration. Compare the panel with a reference clock: date, weekday, `HH:MM` and seconds
match and advance on their own, with no hardcoded values visible.

**Acceptance Scenarios**:

1. **Given** the panel is wired to the ESP32 and the device boots, **When** the display starts,
   **Then** the panel initializes, shows the static layout (separator lines, fonts, colors,
   180° orientation identical to the reference sample) and no garbage pixels or wrong colors.

2. **Given** time is synchronized, **When** each second elapses, **Then** the seconds field
   advances by one, the `HH:MM` field changes on the minute boundary, and the date and weekday
   change at local midnight — all in the configured time zone.

3. **Given** the device has never synchronized time since boot, **When** the layout is shown,
   **Then** the date, weekday, time and seconds fields show the dash placeholders from FR-007
   (not a misleading epoch time) until the first synchronization completes.

4. **Given** time was synchronized and Wi-Fi is lost, **When** the network drops, **Then** the
   time fields keep advancing from the internal clock without blanking or freezing.

---

### User Story 2 — Live Temperature and Weather Icon (Priority: P2)

As a user, I want the current outdoor temperature and a matching weather icon on the panel,
so that I can see current conditions at a glance.

**Why this priority**: Weather is the second purpose of the device, and the dynamic icon
selection is the new data-handling requirement of this feature.

**Independent Test**: With a valid weather API configuration, wait for a weather refresh and
compare the panel to the weather provider's current temperature and icon code for the
configured location. Repeat with a different icon code (day vs. night, rain, snow, etc.) and
confirm the matching icon file is shown.

**Acceptance Scenarios**:

1. **Given** a weather refresh succeeds with temperature `+25.4` and icon code `01d`, **When**
   the panel updates, **Then** it shows the temperature rounded to a whole number with sign and
   degree mark (`+25°`) and the icon whose file name is `01d` + `.bmp`.

2. **Given** the temperature is below zero or exactly zero, **When** it is displayed, **Then**
   it shows a minus sign for negative values (`-7°`) and `0°` for zero, and still fits in its
   reserved area.

3. **Given** a later refresh returns a different icon code (e.g. `01d` → `10n`), **When** the
   panel updates, **Then** the previous icon is replaced by the new one without restarting
   the device or disturbing the time fields.

4. **Given** the weather provider returns an icon code for which no icon file exists, **When**
   the panel updates, **Then** the temperature is still shown, the icon area is blank, the
   condition is logged as a warning, and nothing crashes.

5. **Given** weather data is stale (older than twice the refresh interval) or has never been
   obtained, **When** the panel updates,
   **Then** stale data is shown last-known with the temperature in dim gray (distinct from fresh
   white), and "unavailable" is shown as a placeholder (`--°`, no icon) — never as a
   fake temperature.

---

### User Story 3 — Live Sync Status Indicator (Priority: P3)

As a user, I want a small status indicator with a short label at the bottom of the panel, so
that I can tell whether the time and weather I am seeing are trustworthy.

**Why this priority**: Required by the constitution (explicit sync/stale/unavailable states)
and replaces the hardcoded `synced` + green dot of the sample. It is lower priority because
the clock and weather are useful even before this indicator is dynamic.

**Independent Test**: Boot the device and observe the indicator moving through its states
while Wi-Fi is turned off/on and NTP/weather become reachable/unreachable.

**Acceptance Scenarios**:

1. **Given** time is synchronized and weather is fresh, **When** the status is shown, **Then**
   the green status icon and the label `synced` are displayed.

2. **Given** time is synchronized but Wi-Fi is down, or weather is stale or unavailable,
   **When** the status is shown, **Then** the yellow status icon and the label `no wifi`,
   `stale` or `no wx` (per FR-014 priority) are displayed.

3. **Given** time has not been synchronized since boot, **When** the status is shown, **Then**
   the gray status icon and the label `no sync` are displayed.

4. **Given** the state changes (e.g. Wi-Fi returns and NTP syncs), **When** the change occurs,
   **Then** the indicator updates within one second without any user action.

---

### User Story 4 — Stable, Flicker-Free, Non-Blocking Rendering (Priority: P4)

As a user, I want the panel to look steady and keep updating even while the device is busy
with networking, so that the clock never flickers, ghosts or freezes.

**Why this priority**: A LED matrix needs continuous refreshing; poor integration leads to
visible flicker or a frozen picture during Wi-Fi/TLS activity. It is verified after the
functional stories work.

**Independent Test**: Run the device for several hours including forced Wi-Fi drops,
weather refreshes and reconnects; observe the panel for flicker, tearing or frozen seconds.

**Acceptance Scenarios**:

1. **Given** a weather HTTPS request or Wi-Fi reconnect is in progress, **When** seconds tick,
   **Then** the seconds field keeps advancing every second and the picture does not flicker.

2. **Given** only one field changes (e.g. seconds), **When** the panel updates, **Then** the
   other fields do not visibly blink or get redrawn visibly.

---

### Edge Cases

- Weather icon code received in an unexpected form (empty, missing, wrong length, unknown
  suffix other than `d`/`n`) must never be used to build a file path outside the icon set.
- Temperature outside the normal range (e.g. `-40°` or `+45°`) must fit in the temperature
  area without overlapping the icon or lines; extreme/invalid values show the placeholder.
- Temperature that rounds to `-0` must display as `0°`, not `-0°`.
- Time zone/DST transition causes the displayed hour to jump; display follows the clock
  without glitches.
- Weekday/date computed before the first sync must not show 1970 values.
- Panel connected but powered down/disconnected: firmware keeps running, logs the condition,
  and clock logic, Wi-Fi, NTP and weather are unaffected.
- A field value longer than its reserved area (e.g. a long status label) must be
  truncated/clipped rather than overwriting neighboring areas.
- Icon files missing from storage or failing to load must be logged and tolerated.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The firmware MUST drive the 64×64 HUB75-style RGB LED matrix (P3.0, six-bit
  color depth, 1/32 scan, 180° rotation) from the ESP32 and produce the same visual result as
  the reference sample in `python_screen_sample`.
- **FR-002**: The firmware MUST perform the panel's driver-chip start-up configuration that the
  reference sample performs before normal rendering, so that the panel shows correct colors and
  brightness on every power-up.
- **FR-003**: The firmware MUST render all fields using the same fonts, colors, separator lines,
  field positions and bitmap icons as the reference sample (see *Reference Layout*).
- **FR-004**: The date MUST be shown dynamically as `DD.MM.YYYY` in the configured time zone.
- **FR-005**: The weekday MUST be shown dynamically as a two-letter abbreviation (Cyrillic, as in
  the sample: `ПН ВТ СР ЧТ ПТ СБ ВС`) next to the date.
- **FR-006**: The time MUST be shown dynamically as `HH:MM` (24-hour) in the large font with the
  seconds as `:SS` in the small font, updated once per second.
- **FR-007**: Before the first successful time synchronization the fields MUST show dash
  placeholders in their normal positions: date `--.--.----`, weekday `--`, time `--:--`,
  seconds `:--`.
- **FR-008**: The temperature MUST be shown dynamically from the latest weather data as a
  rounded integer with explicit `+` for positive values, `-` for negative values, `0` without
  sign, and a degree mark (e.g. `+25°`, `-7°`, `0°`).
- **FR-009**: The weather icon MUST be selected dynamically from the weather provider's icon
  code: the icon file is the code (e.g. `01d`, `10n`) plus the `.bmp` extension from the icon
  set in `python_screen_sample/images`.
- **FR-010**: The weather snapshot shared between modules MUST retain the provider's icon code
  in addition to the numeric condition code and temperature, so the display can choose the icon.
- **FR-011**: The icon code MUST be validated (two digits followed by `d` or `n`, from the
  known icon set) before it is used to select an icon; invalid or unknown codes MUST result in
  no icon being drawn (blank icon area) and a logged warning.
- **FR-012**: When weather data is stale, the temperature MUST be drawn in dim gray (instead
  of white) with the last-known icon still shown; when weather is unavailable, the
  temperature area MUST show `--°` and no weather icon is drawn (per constitution
  Principle III).
- **FR-013**: The status area MUST show a status icon (gray / yellow / green from the sample
  assets; `status_red.bmp` is provided but not used by this feature) and a short text label (≤ 8 characters) derived from current device state: time
  synchronization state, Wi-Fi state and weather freshness.
- **FR-014**: The status mapping MUST be evaluated in this priority order (first match wins):
  gray + `no sync` = time not yet synchronized since boot; yellow + `no wifi` = time synchronized
  but Wi-Fi down; yellow + `no wx` = Wi-Fi up but weather unavailable; yellow + `stale` =
  weather stale; otherwise green + `synced` (time synchronized, Wi-Fi up, weather fresh).
  "Wi-Fi down" means `WIFI_STATE_INIT`, `CONNECTING` or `OFFLINE`.
- **FR-015**: Every displayed value MUST be taken from shared application state; the display
  module MUST NOT contain hardcoded date, weekday, time, temperature, icon or status values
  and MUST NOT fetch data itself.
- **FR-016**: Only fields whose value changed MUST be redrawn; unchanged fields MUST NOT
  flicker and the panel image MUST be refreshed continuously and flicker-free.
- **FR-017**: Panel refreshing and field updates MUST NOT block, and MUST NOT be blocked by,
  Wi-Fi, NTP or weather tasks.
- **FR-018**: The display module MUST keep the existing display abstraction so the LED matrix
  is selectable as a display type at build time (exactly one display driver is compiled in
  and active per build); no business-logic module changes are required to switch between the
  OLED reference display and the LED matrix.
- **FR-019**: Panel pin assignment for the ESP32 MUST be configurable (not hardcoded in logic)
  and documented against the ribbon-cable pinout in `docs/RGB-matrix.md`.
- **FR-020**: Fonts and icon files MUST be stored on the device (flash) and loaded without
  requiring an SD card or other removable storage.
- **FR-021**: A missing, corrupt or unreadable font/icon asset MUST be logged and MUST NOT
  crash or reboot the device; remaining fields MUST continue to render.
- **FR-022**: Display lifecycle events (panel init success/failure, icon changes, status
  changes) MUST be logged at INFO or higher, consistent with constitution Principle VIII.
- **FR-023**: Formatting logic for date, weekday, time, temperature, icon file selection and
  status mapping MUST be pure functions testable on the host without ESP32 hardware.
- **FR-024**: Project documentation (architecture, modules, deployment, `docs/RGB-matrix.md`)
  MUST be updated with the LED matrix wiring, configuration options and asset handling.

### Reference Layout (from `python_screen_sample/code.py`, 64×64 pixels)

| Field | Position (x, y) | Font | Color |
|-------|-----------------|------|-------|
| Date `DD.MM.YYYY` | 2, 4 | 6×12 | white |
| Weekday | 51, 14 | 6×9 | cyan |
| Time `HH:MM` | 1, 18 | 9×18 bold | white |
| Seconds `:SS` | 45, 22 | 6×9 | gray `#999999` |
| Separator lines | y=12 (width 43), y=27 (width 60), y=55 (width 60) | — | blue `#639BFF`, blue `#639BFF`, gray `#696A6A` |
| Temperature | 25, 41 | 10×20 | white |
| Weather icon | 1, 30 | bitmap | per icon file |
| Status icon | 2, 58 | bitmap | gray / yellow / green |
| Status label | 8, 60 | 4×6 | gray `#666666` |

### Key Entities

- **Display Payload**: The set of values the display needs at one moment: date text, weekday,
  time text, seconds text, temperature text, weather icon identifier, weather freshness, and
  status (icon color + label).
- **Weather Snapshot**: Latest weather data held in shared state: temperature, numeric
  condition code, provider icon code, fetch timestamp and freshness (fresh / stale /
  unavailable). Icon code is the new attribute added by this feature.
- **Device Status**: Time-sync state, Wi-Fi state and weather freshness combined into one of
  one of three indicator icons (gray / yellow / green) with a short label.
- **Panel Configuration**: Panel size, color depth, rotation, scan layout and ESP32 pin
  assignment for the LED matrix.
- **Display Assets**: Fonts (4×6, 6×9, 6×12, 9×18 bold, 10×20), 18 weather icons
  (`01d … 50n`) and status icons (`status_gray`, `status_yellow`, `status_green` used;
  `status_red` provided but unused) stored in device flash.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: After power-on the panel shows a correct, fully rendered layout within 5 seconds,
  and shows correct time within 30 seconds of Wi-Fi being available.
- **SC-002**: Over a 24-hour run, the displayed time never differs from a reference clock by
  more than 1 second, and the seconds field never skips or freezes for more than 1 second.
- **SC-003**: For 100% of the 18 OpenWeather icon codes, the displayed icon matches the code
  of the latest successful weather response.
- **SC-004**: The displayed temperature matches the weather provider's current temperature
  (rounded to whole degrees) after each successful refresh in 100% of observed refreshes.
- **SC-005**: The status indicator reflects a Wi-Fi/NTP/weather state change within 1 second of
  the state change in 100% of tested transitions (synced, weather stale, not synced).
- **SC-006**: During forced Wi-Fi loss and weather refresh cycles over 1 hour, no visible
  flicker, tearing or frozen seconds is observed on the panel.
- **SC-007**: No hardcoded date, weekday, time, temperature, icon or status value exists in the
  display module (verified by code review and by host tests with varying inputs).
- **SC-008**: Missing icon, invalid icon code or absent panel never causes a reboot or stops
  the clock/network functions across tested failure cases.

## Assumptions

- The LED matrix becomes the primary display for the device; the existing OLED driver remains
  available as an alternative selected at build time (one display per build).
- The panel is the same P3.0 64×64 module wired per `docs/RGB-matrix.md`; the ribbon pinout
  there lists Raspberry Pi Pico pins, so the ESP32 GPIO mapping is a design-time decision
  (recorded in documentation, configurable per FR-019).
- "Same libraries and algorithms" means: the same bitmap font files, BMP icon files, panel
  start-up register sequence and field layout are reused; ESP32 equivalents of the display
  framework are chosen at planning time.
- Weather provider remains OpenWeather over HTTPS as in the MVP; the icon code (e.g. `01d`)
  is taken from the same response that already supplies the current temperature and condition.
- Units remain as configured in the MVP (default metric); the degree mark is shown without a
  unit letter, as in the sample.
- Weekday abbreviations are fixed Cyrillic two-letter strings matching the sample; general
  locale configuration remains out of scope (consistent with the MVP clarification).
- The MVP hourly forecast is not shown on the LED layout (the reference layout has no space
  for it); forecast data remains in shared state for a future screen.
- Status labels are fixed by FR-014 (`synced`, `no wifi`, `no wx`, `stale`, `no sync`) and
  fit in the 4×6 font in the reserved width.
- Brightness is fixed at the sample's level; brightness control is out of scope.
- Time zone, DST, Wi-Fi, NTP and weather refresh behavior are inherited unchanged from
  `001-mvp-clock`.

## Embedded & Security Constraints *(Kronos Constitution)*

- [ ] Flash/RAM impact assessed (Principle I — Embedded-First): fonts, 21 BMP assets
  (≈1.8 KB per weather icon), frame buffer and continuous panel refresh must fit the
  520 KB SRAM / 4 MB flash budget alongside TLS; the matrix driver dependency must be
  evaluated before adoption.
- [ ] Network operations non-blocking with timeouts (Principle IV): display refresh runs
  independently of network tasks (FR-017).
- [ ] HTTPS used for all external calls; no hardcoded secrets (Principle VII): unchanged;
  no new credentials introduced.
- [ ] Serial log coverage planned for new events (Principle VIII): FR-022.
- [ ] Host-testable logic isolated from hardware drivers (Principle IX): FR-023.
- [ ] Display state covers all offline/stale/error cases (Principles III, XI): FR-007,
  FR-012, FR-013, FR-014, FR-021.
- [ ] Display abstraction preserved (Principle V): FR-015, FR-018; the constitution's
  technology stack lists OLED as the reference display — a PATCH-level wording amendment to
  add the LED matrix is expected.
