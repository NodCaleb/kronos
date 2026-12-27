# Contract: Configuration (Kconfig)

Configured with `idf.py menuconfig` → *Kronos Ambient Light* (visible only with the LED matrix
backend), or in `sdkconfig.defaults` / `sdkconfig.local`. Defaults suit a common photo resistor
(~10 kΩ lit / several hundred kΩ dark) with a 10 kΩ fixed resistor.

| Symbol | Type | Default | Range | Meaning |
|--------|------|---------|-------|---------|
| `KRONOS_AUTO_BRIGHTNESS` | bool | `y` | - | Enable dynamic brightness. `n` → fixed `KRONOS_MATRIX_BRIGHTNESS`, ADC not touched |
| `KRONOS_AUTO_BRIGHTNESS_MIN` | int | 8 | 1..`KRONOS_AUTO_BRIGHTNESS_MAX` | Level in the darkest room (never lower; never 0) |
| `KRONOS_AUTO_BRIGHTNESS_MAX` | int | 255 | 1..255 | Level in a bright room |
| `KRONOS_LIGHT_DARK_MV` | int | 150 | 0..3100 | Pin voltage (after inversion) at or below which `MIN` applies |
| `KRONOS_LIGHT_BRIGHT_MV` | int | 1500 | 1..3100 | Pin voltage at or above which `MAX` applies; must be > `DARK_MV` |
| `KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS` | int | 1000 | 200..10000 | Filter time constant; ~3× this is the time to follow a step |
| `KRONOS_LIGHT_SENSOR_GPIO` | int | 34 | 32..39 (ADC1) | Divider midpoint input; must not equal any `KRONOS_MATRIX_PIN_*` |
| `KRONOS_LIGHT_SENSOR_INVERTED` | bool | `n` | - | `n`: photo resistor on the 3V3 side, `y`: photo resistor on the GND side |
| `KRONOS_LIGHT_CALIBRATION_LOG` | bool | `n` | - | Log `mv` and level once per second at INFO |

Fallback level on a measurement fault = existing `KRONOS_MATRIX_BRIGHTNESS`.

## Build-time validation (`ambient_light_config.h`)

The build fails with a message naming the symbols when:

- `KRONOS_AUTO_BRIGHTNESS_MIN > KRONOS_AUTO_BRIGHTNESS_MAX`
- `KRONOS_LIGHT_DARK_MV >= KRONOS_LIGHT_BRIGHT_MV`
- `KRONOS_LIGHT_SENSOR_GPIO` equals any `KRONOS_MATRIX_PIN_*` (R1, G1, B1, R2, G2, B2, A, B, C, D, E,
  LAT, OE, CLK)

## Wiring

```text
3V3 ──[ photo resistor ]──┬──[ 10 kΩ fixed ]── GND        KRONOS_LIGHT_SENSOR_INVERTED = n
                          ├── GPIO34 (ADC1_CH6)
                          └──[ 100 nF ]── GND (recommended)

3V3 ──[ 10 kΩ fixed ]──┬──[ photo resistor ]── GND         KRONOS_LIGHT_SENSOR_INVERTED = y
                       ├── GPIO34
                       └──[ 100 nF ]── GND (recommended)
```

(The 100 nF capacitor goes from the GPIO34 node to GND in both variants.)

## Calibration procedure (to be copied into `docs/RGB-matrix.md`)

1. Set `KRONOS_LIGHT_CALIBRATION_LOG=y`, build, flash, open `idf.py monitor`.
2. Note `mv` in the darkest room → set `KRONOS_LIGHT_DARK_MV` slightly above it.
3. Note `mv` in the brightest typical condition → set `KRONOS_LIGHT_BRIGHT_MV` slightly below it.
4. Set `KRONOS_LIGHT_CALIBRATION_LOG=n`, rebuild.
