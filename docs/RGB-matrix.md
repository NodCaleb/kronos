# RGB Matrix P3.0 64x64 info

The panel is a 64x64 HUB75 module with FM6126A column drivers and 1/32 scan (five row-address
lines A–E). It is driven by the Raspberry Pi Pico CircuitPython sample in `python_screen_sample\`
and, in this firmware, by an ESP32 through the `esphome/esp-hub75` I2S DMA driver.

## Ribbon cable pinout

| Index | Color  | Pin | Pico (sample) | ESP32 (default) | Kconfig option                 |
|-------|--------|-----|---------------|-----------------|--------------------------------|
| 0     | Brown  | R1  | GP02          | GPIO25          | `KRONOS_MATRIX_PIN_R1`         |
| 1     | Red    | G1  | GP03          | GPIO26          | `KRONOS_MATRIX_PIN_G1`         |
| 2     | Orange | B1  | GP04          | GPIO27          | `KRONOS_MATRIX_PIN_B1`         |
| 3     | Yellow | N   | GND           | GND             | —                              |
| 4     | Green  | R2  | GP05          | GPIO14          | `KRONOS_MATRIX_PIN_R2`         |
| 5     | Blue   | G2  | GP08          | GPIO32          | `KRONOS_MATRIX_PIN_G2`         |
| 6     | Purple | B2  | GP09          | GPIO13          | `KRONOS_MATRIX_PIN_B2`         |
| 7     | Gray   | LE  | GP22          | GPIO18          | `KRONOS_MATRIX_PIN_E`          |
| 8     | White  | LA  | GP10          | GPIO23          | `KRONOS_MATRIX_PIN_A`          |
| 9     | Black  | LB  | GP16          | GPIO19          | `KRONOS_MATRIX_PIN_B`          |
| 10    | Brown  | LC  | GP18          | GPIO5           | `KRONOS_MATRIX_PIN_C`          |
| 11    | Red    | LD  | GP20          | GPIO17          | `KRONOS_MATRIX_PIN_D`          |
| 12    | Orange | CLK | GP11          | GPIO16          | `KRONOS_MATRIX_PIN_CLK`        |
| 13    | Yellow | LAT | GP12          | GPIO4           | `KRONOS_MATRIX_PIN_LAT`        |
| 14    | Green  | CE  | GP13          | GPIO33          | `KRONOS_MATRIX_PIN_OE`         |
| 15    | Blue   | GND | GND           | GND             | —                              |

### Notes

- **"LE" is address line E, not a latch.** The sample passes GP22 in `addr_pins`
  (`[GP10, GP16, GP18, GP20, GP22]`), so ribbon pin 7 is the fifth row-address line needed for
  64 rows. The real latch is "LAT" (pin 13).
- **"CE" is the output-enable (OE) line.**
- Pins can be changed in `idf.py menuconfig` → *Kronos Display* → *LED matrix* → *Panel GPIO pins*.
  The defaults avoid flash pins (6–11), input-only pins (34–39), UART0 (1, 3) and the strapping
  pins 0, 2, 12 and 15, and leave the OLED I2C pins (21, 22) free.
- **Common ground**: connect the ESP32 GND, ribbon GND (pins 3 and 15) and the panel power supply
  GND together.
- **Power**: the panel needs its own regulated 5 V supply (several amps at full white). Never
  power it from the ESP32 board. A 64x64 panel can draw about 4 A at full brightness; the clock
  layout uses only a fraction of that, and the brightness settings can lower it (with dynamic
  brightness the panel dims in a dark room, see below; `KRONOS_MATRIX_BRIGHTNESS` is then the
  fixed fallback level).
- **ESP32 supply decoupling (verified on hardware)**: when the ESP32 and the panel shared one 5 V
  supply, the panel's current pulses made the ESP32 reboot in a loop (a blinking "Loading
  config..." message; the 5 V pin read 4.8–4.85 V). Fixes: feed the ESP32 with its own short
  wire pair from the supply terminals (star wiring, not through the panel connector) and put a
  470–1000 µF electrolytic (≥ 10 V, `+` to 5 V) plus a 100 nF ceramic across the ESP32's 5 V and
  GND pins, close to the board. Adding the capacitors resolved the reboot loop.
  `CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7=y` in `sdkconfig.defaults` lowers the brownout trigger as an
  extra margin.
- **Level shifting**: the ESP32 outputs 3.3 V logic. The Pico drove the same panel with 3.3 V
  directly, so no level shifter is used by default. If the picture is unstable, add a 74HCT245
  (or similar) buffer between the ESP32 and the ribbon.

## Display behavior (firmware)

- 6-bit colour depth (`CONFIG_HUB75_BIT_DEPTH_6`), 180° rotation, single DMA buffer.
- The FM6126A register initialisation that the sample performs with its `c12`/`c13` loops is done
  by the driver (`Hub75ShiftDriver::FM6126A`). If the panel stays dark or dim, port those loops as
  a pre-init step (task T044).

## Dynamic brightness (photo resistor)

The panel can follow the room light: a photo resistor (LDR) and a fixed resistor form a voltage
divider read by an ADC1 pin, and the brightness goes between a minimum (dark room) and a maximum
(bright room). Everything is set at compile time; the feature is on by default.

### Wiring

Any LDR works; the defaults suit a typical one (about 10 kΩ lit, several hundred kΩ dark) with a
10 kΩ fixed resistor. The default input is GPIO34 (ADC1, input only, free of panel pins).

```text
3V3 ──[ photo resistor ]──┬──[ 10 kΩ fixed ]── GND      KRONOS_LIGHT_SENSOR_INVERTED = n
                          ├── GPIO34
                          └──[ 100 nF ]── GND (recommended)

3V3 ──[ 10 kΩ fixed ]──┬──[ photo resistor ]── GND       KRONOS_LIGHT_SENSOR_INVERTED = y
                       ├── GPIO34
                       └──[ 100 nF ]── GND (recommended)
```

Keep the leads short and away from the panel ribbon; the 100 nF capacitor from the GPIO34 node to
GND suppresses noise from the panel signals. Use only ADC1 pins (GPIO32–39): ADC2 conflicts with
Wi-Fi. The build fails if the pin is also used by a panel signal.

### Configuration (`idf.py menuconfig` → *Kronos Ambient Light*)

| Option | Default | Meaning |
|---|---|---|
| `KRONOS_AUTO_BRIGHTNESS` | `y` | `n` keeps the fixed `KRONOS_MATRIX_BRIGHTNESS`; the ADC is not touched |
| `KRONOS_AUTO_BRIGHTNESS_MIN` | 8 | brightness in the darkest room (1–255, never 0) |
| `KRONOS_AUTO_BRIGHTNESS_MAX` | 255 | brightness in a bright room |
| `KRONOS_LIGHT_DARK_MV` | 150 | sensor voltage at or below which the minimum applies |
| `KRONOS_LIGHT_BRIGHT_MV` | 1500 | sensor voltage at or above which the maximum applies (> dark) |
| `KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS` | 1000 | smoothing time constant; the display follows a light change in about 3× this |
| `KRONOS_LIGHT_SENSOR_GPIO` | 34 | ADC1 input (32–39) |
| `KRONOS_LIGHT_SENSOR_INVERTED` | `n` | `y` when the photo resistor is on the GND side of the divider |
| `KRONOS_LIGHT_CALIBRATION_LOG` | `n` | log the measured millivolts and level once per second |

Between the two thresholds the brightness follows a squared curve (eyes see low light levels
more finely), smoothed over time so there is no flicker. If the sensor stops working (ADC error)
the panel falls back to `KRONOS_MATRIX_BRIGHTNESS`, one warning is logged, and dynamic brightness
resumes by itself when readings return. An unplugged or fully dark sensor reads like a dark room
and gives the minimum brightness; that is not treated as a fault.

### Calibration

1. Set `KRONOS_LIGHT_CALIBRATION_LOG=y`, build, flash and run `idf.py monitor`.
2. Note `mv` in the darkest room; set `KRONOS_LIGHT_DARK_MV` slightly above it.
3. Note `mv` in the brightest typical condition; set `KRONOS_LIGHT_BRIGHT_MV` slightly below it.
4. Set `KRONOS_LIGHT_CALIBRATION_LOG=n` and rebuild.

If the lowest brightness looks banded or flickers (6-bit colour depth), raise
`KRONOS_AUTO_BRIGHTNESS_MIN`.

## Hardware validation log

Results of the hardware tasks (T022, T033, T039, T042, T043, T043a) are recorded here when run.

| Date | Check | Result |
|------|-------|--------|
| —    | —     | not run yet |
