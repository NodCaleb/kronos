# Feature Specification: Dynamic Display Brightness from Ambient Light

**Feature Branch**: `003-dynamic-brightness`

**Created**: 2026-12-14

**Status**: Draft

**Input**: User description: "I would like add dynamic brightness feature. Having photo resistor connected with another resistor forming voltage divider to a suitable pin, device should adjust brightness of the LED screen making it less in dark room. Brightness adjustment should be configurable in config file (compile time) - min max level and/or sensitivity, whatever is more suitable in my case."

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Display dims in a dark room (Priority: P1)

The clock sits in a bedroom or living room. During the day, with the room lit, the LED matrix is shown at a bright, easily readable level. When the room gets dark (evening, lights off), the matrix automatically becomes noticeably dimmer so it no longer lights up the room or hurts the eyes, while the time stays readable. When light returns, the display brightens again without any manual action.

**Why this priority**: This is the whole point of the feature: a clock that is comfortable to live with at night. Everything else tunes or protects this behavior.

**Independent Test**: Cover the light sensor with a hand (or switch off the room light) and observe that the matrix dims within a few seconds; uncover it (or switch the light on) and observe that it brightens again.

**Acceptance Scenarios**:

1. **Given** the device is running in a brightly lit room, **When** the room light is switched off, **Then** the display brightness gradually decreases to the configured minimum level (or a level proportional to the remaining light) and the clock remains legible.
2. **Given** the display is dimmed in a dark room, **When** the room light is switched on, **Then** the display brightness gradually increases to the configured maximum level (or a level proportional to the light).
3. **Given** ambient light is at an intermediate level, **When** the device is running, **Then** the display brightness is between the configured minimum and maximum levels, and is higher for brighter surroundings than for darker ones.

---

### User Story 2 - Smooth, flicker-free adjustment (Priority: P2)

Small or brief light changes (a shadow passing over the sensor, a car's headlights, mains-light flicker, sensor noise) must not make the display visibly flicker, pulse, or "hunt" between levels. Brightness changes appear as a slow, smooth fade rather than abrupt jumps.

**Why this priority**: A dimming display that twitches is more annoying than one with fixed brightness. Stability is required for the feature to be pleasant, but it builds on the basic behavior of Story 1.

**Independent Test**: Wave a hand quickly over the sensor for a second, and hold the light at a borderline level; verify the display does not visibly flicker or oscillate, and that real, sustained changes are still followed.

**Acceptance Scenarios**:

1. **Given** steady ambient light, **When** the sensor reading has small random fluctuations, **Then** the displayed brightness does not visibly change.
2. **Given** ambient light changes briefly (shorter than the configured response time), **When** it returns to the previous level, **Then** the displayed brightness stays essentially unchanged.
3. **Given** ambient light changes substantially and stays changed, **When** the response time elapses, **Then** the brightness reaches the new target through a gradual transition, not a single abrupt step.

---

### User Story 3 - Tune behavior for my room and sensor at build time (Priority: P2)

The owner can set, in the project configuration (compile time, alongside the other display settings), the minimum and maximum brightness levels, the light levels at which the minimum and maximum apply ("dark" and "bright" thresholds, which define sensitivity for a particular sensor/resistor pair), how fast brightness reacts, and which input pin the light sensor is connected to. Sensible defaults work for a typical photo resistor with a typical fixed resistor without any changes.

**Why this priority**: Every photo resistor / divider combination and every room differs; configurability makes the feature usable in the owner's setup, but the defaults already deliver the basic experience.

**Independent Test**: Change the minimum brightness, maximum brightness, and thresholds in the configuration, rebuild, and verify the display's darkest and brightest levels and the light levels at which they are reached follow the new values.

**Acceptance Scenarios**:

1. **Given** a configured minimum brightness of X, **When** the room is completely dark, **Then** the display brightness settles at X (never below it, so the clock never becomes invisible).
2. **Given** a configured maximum brightness of Y, **When** the room is brightly lit, **Then** the display brightness settles at Y (never above it).
3. **Given** the "dark" and "bright" light thresholds are changed, **When** ambient light is at those thresholds, **Then** the minimum and maximum brightness are applied respectively.
4. **Given** the dynamic brightness feature is disabled in configuration, **When** the device runs, **Then** the display uses the fixed brightness exactly as before this feature, and no light sensor is required.
5. **Given** invalid configuration (minimum higher than maximum, thresholds reversed, out-of-range values), **When** the firmware is built, **Then** the build is rejected or the values are constrained with a clear message, rather than producing undefined behavior.

---

### User Story 4 - Safe behavior when the sensor is missing or faulty (Priority: P3)

If the light measurement cannot be obtained (the analog input fails to initialize or repeatedly fails to read), the device keeps working: the clock and weather are unaffected and the display falls back to a safe, readable brightness instead of going dark or flickering. The condition is reported in the serial log. A sensor that is unplugged or broken in a way that merely pulls the input to the dark end is indistinguishable from a genuinely dark room; in that case the display stays at the (still legible) minimum level.

**Why this priority**: Protects the primary clock function from a hardware or driver problem, but occurs rarely.

**Independent Test**: Force the light measurement to fail (e.g., in a host test or by selecting an unusable input); verify the display shows at the safe fallback brightness, the clock runs normally, and the log reports the problem.

**Acceptance Scenarios**:

1. **Given** the light measurement cannot be initialized at boot, **When** the device starts, **Then** the display is shown at the fallback brightness and a warning is logged.
2. **Given** the measurement starts failing while running, **When** the failure persists, **Then** the display moves to the fallback brightness and a warning is logged once (not repeatedly flooding the log).
3. **Given** the measurement works again, **When** readings become valid, **Then** automatic brightness resumes.

---

### Edge Cases

- Display backend is the OLED (no brightness-controlled LED matrix): the feature has no effect there and must not break the build or runtime.
- Device boots in a dark room: the display should start at an appropriate level quickly (not flash at full brightness for a long time before dimming).
- Ambient light flickers at mains frequency (e.g., artificial lighting): readings must be averaged so this is not visible on the display.
- Reading is exactly at a threshold: no oscillation between two levels (needs hysteresis or smoothing).
- Very bright direct light saturates the sensor: brightness stays at the maximum level, no overflow or wrap-around.
- Very low minimum brightness (e.g., 1): the display must remain legible, and the configured range limits what the owner can set to something that is still visible.
- Sensor input shared with or conflicting with a pin already used by the display: configuration must not allow selecting an input already used by the panel.
- Brightness adjustment must not interrupt or visibly glitch time updates, weather updates, or the Wi-Fi/NTP behavior.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The system MUST measure ambient light using a photo resistor connected through a voltage divider (with a fixed resistor) to a single analog input of the controller.
- **FR-002**: The system MUST automatically adjust the LED matrix brightness based on the measured ambient light: darker surroundings produce a dimmer display, brighter surroundings produce a brighter display, within the configured range.
- **FR-003**: The brightness mapping MUST be monotonic (brighter surroundings never result in a dimmer display) and MUST be bounded by the configured minimum and maximum brightness.
- **FR-004**: The system MUST apply brightness changes gradually (smooth fade) and MUST filter out sensor noise and brief light changes so that the display does not flicker or oscillate.
- **FR-005**: The system MUST allow the following to be configured at compile time in the project configuration file, with documented defaults and valid ranges:
  - the minimum brightness level;
  - the maximum brightness level;
  - the ambient light levels that correspond to the minimum ("dark") and maximum ("bright") brightness (sensitivity/calibration);
  - the response speed (how quickly brightness follows light changes);
  - the analog input pin for the light sensor;
  - enabling/disabling the dynamic brightness feature.
- **FR-006**: When dynamic brightness is disabled, the system MUST use the existing fixed brightness setting and MUST NOT require or read the light sensor.
- **FR-007**: The system MUST reject or clearly constrain invalid configuration (minimum above maximum, reversed thresholds, out-of-range values, pin conflicting with display pins) at build time.
- **FR-008**: The system MUST detect a failing light measurement (initialization failure or persistent read errors), fall back to a safe, readable brightness, continue normal operation of time and weather display, and resume automatic adjustment when measurements succeed again. Detection of an unplugged sensor by its voltage alone is out of scope (see Assumptions).
- **FR-009**: The system MUST log, in the serial log, the feature's state at startup (enabled/disabled, range, pin) and significant events (sensor fault detected/cleared); periodic brightness changes SHOULD be logged only at debug level to avoid flooding the log.
- **FR-010**: Brightness measurement and adjustment MUST NOT block or delay the clock, weather, Wi-Fi, or time synchronization functions, and MUST NOT cause visible glitches in the displayed content.
- **FR-011**: The brightness-mapping logic (conversion of a light reading into a brightness level, including limits, smoothing, and fault handling) MUST be testable independently of the hardware.
- **FR-012**: The feature MUST be documented, including the wiring of the photo resistor and fixed resistor (which pin, which resistor on which side of the divider), the configuration options, and a short calibration procedure for choosing "dark" and "bright" thresholds.

### Key Entities

- **Ambient light reading**: A periodically sampled, averaged measure of room brightness derived from the voltage divider. Key attributes: raw value, filtered value, validity (plausible / missing).
- **Brightness policy**: The compile-time configuration that defines how light maps to display brightness: minimum level, maximum level, "dark" and "bright" light thresholds, response speed, fallback level, enabled flag, sensor pin.
- **Display brightness level**: The current brightness applied to the LED matrix, always within the policy's minimum and maximum, changing gradually towards the target.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: When the room light is switched off, the display reaches its dimmed level within 5 seconds (default configuration), and reaches the brighter level within 5 seconds after the light is switched on.
- **SC-002**: In steady lighting for at least 10 minutes, the display shows no visible brightness flicker or oscillation (zero perceptible brightness changes on a stable sensor).
- **SC-003**: At the configured minimum brightness in a fully dark room, the time remains readable from at least 2 meters, and the display's emitted light is clearly lower than at maximum brightness.
- **SC-004**: The owner can change the minimum, maximum, thresholds, and pin in the configuration file and see the new behavior after a single rebuild, without changing any source code.
- **SC-005**: With the light measurement failing, the device starts and shows the clock at the fallback brightness within the usual startup time, and no clock, weather, or network function is affected.
- **SC-006**: The brightness feature adds no perceptible delay to the per-second clock update (no missed or late time updates attributable to brightness handling over 24 hours of operation).

## Assumptions

- The feature applies to the 64x64 RGB LED matrix display backend; the OLED backend is unaffected (the feature is inactive there).
- The photo resistor and fixed resistor form a voltage divider connected to a free analog-capable pin of the ESP32 that is not used by the LED matrix or other peripherals; the default pin is chosen accordingly and is configurable.
- The default thresholds and range are suitable for a common photo resistor (roughly 10 kΩ in light / hundreds of kΩ in dark) with a 10 kΩ fixed resistor; owners with different parts adjust the thresholds in the configuration (sensitivity).
- Both "min/max level" and "sensitivity (dark/bright thresholds)" are provided, as they together fully describe the mapping for this hardware: min/max set the output range, thresholds set the input range.
- Configuration is compile-time only (project configuration file); runtime changes, user buttons, a smartphone app, or time-of-day schedules are out of scope.
- The brightness-to-light mapping is a smooth monotonic curve between the thresholds; the specific curve shape is a design decision for the planning phase.
- The existing fixed brightness setting remains available and is used as the fallback and as the value when the feature is disabled.
- Fully turning the display off in darkness is out of scope; the display always stays at least at the minimum level.
- A voltage near the dark end cannot be told apart from a disconnected sensor on this hardware (a very dark photo resistor is hundreds of kΩ), so only measurement failures are treated as sensor faults; an unplugged sensor results in the minimum level, which stays legible.
- Which side of the voltage divider the photo resistor sits on depends on the owner's wiring; both orientations are supported by a single compile-time setting.

## Embedded & Security Constraints *(Kronos Constitution)*

- [x] Flash/RAM impact assessed (Principle I — Embedded-First): a single periodic sampling activity with a tiny state footprint; no dynamic allocation required (FR-010)
- [x] Network operations non-blocking with timeouts (Principle IV): feature performs no network operations; must not block network or clock tasks (FR-010)
- [x] HTTPS used for all external calls; no hardcoded secrets (Principle VII): no external calls and no secrets involved
- [x] Serial log coverage planned for new events (Principle VIII): FR-009
- [x] Host-testable logic isolated from hardware drivers (Principle IX): FR-011
- [x] Display state covers all offline/stale/error cases (Principles III, XI): sensor-fault fallback keeps the clock visible (FR-008); unaffected by network state
