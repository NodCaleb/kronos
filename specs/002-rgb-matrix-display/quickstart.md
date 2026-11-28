# Quickstart Validation Guide: RGB LED Matrix Display — 002-rgb-matrix-display

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26

Runnable validation scenarios for the feature. Data structures: [data-model.md](data-model.md).
Interfaces: [contracts/](contracts/). Commands are PowerShell.

## Prerequisites

**Hardware**
- ESP32-WROOM-32 dev board; USB cable
- 64×64 P3.0 HUB75 panel (FM6126A-class), **separate 5 V supply (≥ 4 A)** with common GND
  to the ESP32
- Ribbon wiring per [research R3](research.md#r3--esp32-gpio-assignment) (GPIO table)
- Wi-Fi with internet access; `main\secrets.h` created from `main\secrets.h.example`

**Software**
- ESP-IDF 5.5.0 environment (`idf.py` on PATH)
- CMake ≥ 3.16 and a C compiler for host tests (`tests\host\run_tests.bat`)
- Python (only to regenerate assets)

## Scenario V1 — Host tests (no hardware)

```powershell
cd tests\host
.\run_tests.bat
```

Run it from a normal PowerShell window, not the ESP-IDF terminal (its older `cmake` may not know
your Visual Studio version). The script uses `cmake` from PATH and the generator of an existing
`tests\host\build` (MinGW if `gcc` is installed, otherwise CMake's default, e.g. Visual Studio).

Expected: all suites pass, including new ones — `display_format`, `status_indicator`,
`payload_builder`, `weather_parser` icon cases, `matrix_render` (canvas, font, layout,
rendered-sample BMP saved for visual review; panel-init failure stub). The summary must end with
`0 Failures`.

## Scenario V2 — Regenerate assets (only if sample assets change)

```powershell
python tools\gen_assets.py --fonts python_screen_sample\fonts --images python_screen_sample\images --out components\display\matrix\assets
git status --short components\display\matrix\assets
```

Expected: no diff when nothing changed (deterministic output).

## Scenario V3 — Build and flash (LED matrix backend)

```powershell
idf.py set-target esp32
idf.py build
idf.py size
idf.py -p COMx flash monitor
```

Expected: build succeeds with `CONFIG_KRONOS_DISPLAY_LED_MATRIX=y`; app size well below the
1.75 MB OTA slot; log line `LED matrix initialised (64x64, rot=180, depth=6, free_int=…
largest=…)`.

## Scenario V4 — Panel bring-up (US1 / FR-001, FR-002)

1. Power the panel first, then the ESP32.
2. Observe: boot messages (`Kronos v0.1.0`, `Connecting Wi-Fi...`) within 2 s, then the
   layout with dash placeholders and gray status icon + `no sync`.
3. Compare side by side with the working Raspberry Pi panel (same content): orientation
   (180°), colors, fonts, lines, positions. Differences are recorded and the position
   constants in `layout.c` adjusted if needed.

Pass: no dark/dim panel, no wrong colors, no scrambled rows. If dark → R1 fallback
(`panel_pre_init`), try `GENERIC` shift driver; if wrong colors → recheck R/G/B wiring.

## Scenario V5 — Live time and date (US1, SC-001/002)

After Wi-Fi + NTP: date `DD.MM.YYYY`, Cyrillic weekday, `HH:MM`, `:SS` match a reference
clock (±1 s); seconds advance each second; date/weekday roll over at local midnight
(temporarily set `CONFIG_TZ_POSIX` near midnight to check). Disable Wi-Fi at the router:
time keeps running.

## Scenario V6 — Weather temperature and icon (US2, SC-003/004)

1. Wait for the first weather fetch; compare temperature (rounded) and icon with
   openweathermap.org for the configured location.
2. Verify negative/zero/positive formatting (`-7°`, `0°`, `+5°` right-aligned).
3. Block weather API for > 2× refresh interval: temperature dims to gray, icon stays; reboot
   with the API blocked: `--°` and no icon.
4. Unknown icon: temporarily inject `"99x"` in a host/device test hook → blank icon area,
   one WARN log, no crash.

## Scenario V7 — Status indicator (US3, SC-005)

Walk through: boot (gray `no sync`) → synced (green `synced`) → Wi-Fi off (yellow `no wifi`)
→ Wi-Fi on, weather API blocked (yellow `stale`, later after fresh start `no wx`) → restore
(green). Each change appears within 1 s.

## Scenario V8 — Memory gate (research R8)

In the monitor, confirm after the first successful weather fetch: no TLS allocation errors,
and logged `largest` free internal block ≥ 60 KB after display init. If it fails, reduce
`CONFIG_HUB75_BIT_DEPTH_<n>` (for example `CONFIG_HUB75_BIT_DEPTH_5`) and re-run.

## Scenario V9 — Stability soak (US4, SC-006)

Run ≥ 1 hour with two forced Wi-Fi drops and several weather refreshes. Observe: no flicker,
tearing, frozen seconds, or reboot (`monitor` shows no `Guru Meditation`/task WDT).

## Scenario V9b — 24-hour run (US4, SC-002)

Leave the device running for 24 hours with Wi-Fi connected. At the start and end compare the
displayed time with a reference clock (photo or visual); check the serial log for NTP
re-sync entries and no reboot. Record results in `docs/RGB-matrix.md`.

## Scenario V10 — OLED backend still builds (FR-018)

```powershell
idf.py -B build_oled -D SDKCONFIG=build_oled\sdkconfig -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.oled" build
Select-String -Path build_oled\sdkconfig -Pattern "CONFIG_KRONOS_DISPLAY"
```

(`sdkconfig.oled` sets `CONFIG_KRONOS_DISPLAY_OLED=y`; a separate build directory and sdkconfig are
required because the existing `sdkconfig` would otherwise override the defaults.) Expected:
`CONFIG_KRONOS_DISPLAY_OLED=y`, the build links `nopnop2002__ssd1306` rather than
`esphome__esp-hub75`, and it behaves as the
MVP on the SSD1306.

## Done criteria

V1 and V3 pass in CI/dev machine; V4–V9b pass on hardware; V10 builds.
