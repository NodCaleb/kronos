# Quickstart: Validating Dynamic Brightness

Prerequisites: ESP32 board with the 64x64 HUB75 panel (existing setup), photo resistor + 10 kΩ resistor
wired as in [contracts/kconfig.md](./contracts/kconfig.md), ESP-IDF v5.5 shell. Run these only after
the feature has been implemented.

## 1. Host tests (no hardware)

```powershell
cd D:\Sources\kronos\tests\host
.\run_tests.bat
```

Expected: all Unity tests pass, including the new `test_brightness_ctrl.c` (mapping bounds and monotonicity,
filter/dead-band stability, fault entry/recovery, config validity) and the `display_set_brightness` case in
`test_display_matrix.c`.

## 2. Build and flash

```powershell
cd D:\Sources\kronos
idf.py build flash monitor
```

Expected boot log: an `ambient` INFO line listing enabled state, GPIO, min/max, thresholds, inverted flag.
Flash/RAM change should be small; review `idf.py size` (Constitution "Tooling").

## 3. Calibrate thresholds (once per sensor)

Follow the calibration procedure in [contracts/kconfig.md](./contracts/kconfig.md) with
`KRONOS_LIGHT_CALIBRATION_LOG=y`.

## 4. Scenarios (map to spec user stories and success criteria)

| # | Action | Expected |
|---|--------|----------|
| 1 | Cover the sensor with a hand for ~10 s | Display fades to the minimum level within 5 s; clock legible (US1, SC-001, SC-003) |
| 2 | Uncover it | Display fades back to maximum within 5 s (US1, SC-001) |
| 3 | Wave a hand over the sensor for 1 s | No visible flicker or pulse (US2) |
| 4 | Leave steady light for 10 min | No visible brightness changes (SC-002) |
| 5 | Change `KRONOS_AUTO_BRIGHTNESS_MIN/MAX` and thresholds, rebuild | New darkest/brightest levels and trip points (US3, SC-004) |
| 6 | Set `KRONOS_AUTO_BRIGHTNESS=n`, rebuild | Fixed `KRONOS_MATRIX_BRIGHTNESS`; no `ambient` log lines (US3-4) |
| 7 | Set `KRONOS_AUTO_BRIGHTNESS_MIN` above `MAX` | Build fails with a clear `#error` (FR-007) |
| 8 | Set the sensor GPIO to 33 (panel OE) | Build fails with a clear `#error` (FR-007) |
| 9 | Host test: feed `ok=false` for 20 samples, then good samples | Fallback level after 20 failures, one fault event; normal tracking after 20 good reads (US4) |
| 10 | Switch to the OLED backend (`build_oled`) | Builds; no dynamic brightness code or logs (Assumptions) |
| 11 | Run 24 h | No missed clock updates, no watchdog resets (SC-006) |

Watch for risk R-A in [research.md](./research.md): if the minimum level bands or flickers, raise
`KRONOS_AUTO_BRIGHTNESS_MIN`.
