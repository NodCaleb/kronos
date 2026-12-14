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
  layout uses only a fraction of that, and `KRONOS_MATRIX_BRIGHTNESS` can lower it.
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

## Hardware validation log

Results of the hardware tasks (T022, T033, T039, T042, T043, T043a) are recorded here when run.

| Date | Check | Result |
|------|-------|--------|
| —    | —     | not run yet |
