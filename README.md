# Kronos

Kronos is an ESP32 firmware for an IoT digital clock with weather display. The device joins
Wi-Fi, syncs the time over SNTP, fetches the current weather and forecast from OpenWeatherMap,
and renders everything on a 64×64 HUB75 RGB LED matrix (default) or an SSD1306/SH1106 OLED
(build variant). An optional photo resistor adjusts the panel brightness to the room light.

- **Target**: ESP32-WROOM-32, ESP-IDF v5.x
- **Language**: C17 (C++17 for the HUB75 driver glue)
- **License**: MIT, see [LICENSE](LICENSE)

Further documentation lives in [docs/](docs/): [architecture.md](docs/architecture.md),
[deployment.md](docs/deployment.md), [RGB-matrix.md](docs/RGB-matrix.md),
[modules.md](docs/modules.md) and [testing.md](docs/testing.md).

## Features

- Wi-Fi station with exponential back-off reconnect
- SNTP time sync with POSIX timezone support
- Weather fetch over HTTPS (mbedTLS) with cJSON parsing and stale-data handling
- LED matrix renderer with dirty-rectangle updates (64×64 RGB888 shadow canvas)
- Optional ambient-light (LDR) dynamic brightness
- Configuration stored in NVS, so it survives OTA updates

## Hardware

- ESP32-WROOM-32 development board
- 64×64 P3.0 HUB75 RGB LED panel (FM6126A drivers, 1/32 scan)
- 5 V power supply for the panel (several amps at full white)
- Optional: photo resistor and 10 kΩ resistor for auto-brightness
- Optional: SSD1306/SH1106 128×64 OLED (I2C) for the OLED build

## Connecting the RGB LED screen to the ESP32

The panel has a 16-pin ribbon connector. The table below lists the default ESP32 GPIO for each
pin. All pins can be changed in `idf.py menuconfig` → *Kronos Display* → *LED matrix* →
*Panel GPIO pins*.

| Index | Color  | Pin | ESP32 (default) | Kconfig option           |
|-------|--------|-----|-----------------|--------------------------|
| 0     | Brown  | R1  | GPIO25          | `KRONOS_MATRIX_PIN_R1`   |
| 1     | Red    | G1  | GPIO26          | `KRONOS_MATRIX_PIN_G1`   |
| 2     | Orange | B1  | GPIO27          | `KRONOS_MATRIX_PIN_B1`   |
| 3     | Yellow | N   | GND             | —                        |
| 4     | Green  | R2  | GPIO14          | `KRONOS_MATRIX_PIN_R2`   |
| 5     | Blue   | G2  | GPIO32          | `KRONOS_MATRIX_PIN_G2`   |
| 6     | Purple | B2  | GPIO13          | `KRONOS_MATRIX_PIN_B2`   |
| 7     | Gray   | LE  | GPIO18          | `KRONOS_MATRIX_PIN_E`    |
| 8     | White  | LA  | GPIO23          | `KRONOS_MATRIX_PIN_A`    |
| 9     | Black  | LB  | GPIO19          | `KRONOS_MATRIX_PIN_B`    |
| 10    | Brown  | LC  | GPIO5           | `KRONOS_MATRIX_PIN_C`    |
| 11    | Red    | LD  | GPIO17          | `KRONOS_MATRIX_PIN_D`    |
| 12    | Orange | CLK | GPIO16          | `KRONOS_MATRIX_PIN_CLK`  |
| 13    | Yellow | LAT | GPIO4           | `KRONOS_MATRIX_PIN_LAT`  |
| 14    | Green  | CE  | GPIO33          | `KRONOS_MATRIX_PIN_OE`   |
| 15    | Blue   | GND | GND             | —                        |

### Wiring notes

- **Address lines**: "LE" (pin 7) is the fifth row-address line (E), not a latch. The real latch
  is "LAT" (pin 13). "CE" (pin 14) is the output-enable (OE) line.
- **Common ground**: connect the ESP32 GND, the ribbon GND pins (3 and 15) and the panel power
  supply GND together.
- **Panel power**: give the panel its own regulated 5 V supply. Do not power it from the ESP32
  board.
- **ESP32 decoupling**: if the ESP32 resets in a loop when the panel is lit, feed the ESP32 with
  its own wire pair from the supply terminals and add a 470–1000 µF electrolytic (≥ 10 V) plus a
  100 nF ceramic capacitor across its 5 V and GND pins. See
  [docs/RGB-matrix.md](docs/RGB-matrix.md) for details.
- **Logic level**: the ESP32 outputs 3.3 V logic. The panel works with direct connection in
  most cases; add a 74HCT245 buffer if the picture is unstable.
- **Avoid pins**: the defaults avoid flash pins (6–11), input-only pins (34–39), UART0 (1, 3),
  strapping pins (0, 2, 12, 15) and the OLED I2C pins (21, 22).

### Photo resistor (optional)

Connect a photo resistor and a 10 kΩ fixed resistor as a voltage divider to GPIO34 (ADC1). Add a
100 nF capacitor from GPIO34 to GND to reduce noise. The wiring diagrams and calibration steps are
in [docs/RGB-matrix.md](docs/RGB-matrix.md#dynamic-brightness-photo-resistor).

## Prerequisites

1. ESP-IDF v5.x installed. The project targets `esp32` (see `dependencies.lock`).
2. Activate ESP-IDF in the current PowerShell window:

   ```powershell
   . C:\Users\<you>\esp\v5.5\esp-idf\export.ps1
   ```

   Without activation, `idf.py` opens in a separate console that closes immediately. You can also
   use the *ESP-IDF PowerShell* shortcut or the ESP-IDF terminal in VS Code.
3. An OpenWeatherMap account with a One Call 3.0 API key.

## Configuration

Copy the example secrets file and fill in your values:

```powershell
Copy-Item main\secrets.h.example main\secrets.h
```

Edit `main\secrets.h`:

```c
#define CONFIG_WIFI_SSID        "YourNetworkName"
#define CONFIG_WIFI_PASSWORD    "YourWifiPassword"
#define CONFIG_OWM_API_KEY      "your-openweathermap-api-key"
#define CONFIG_WEATHER_LOCATION "lat=51.5074&lon=-0.1278"
#define CONFIG_TZ_POSIX         "GMT0BST,M3.5.0/1,M10.5.0"
```

> `main\secrets.h` is gitignored and must never be committed. Check with `git status` before every
> commit.

## Building and uploading the firmware

Replace `COM3` with the serial port of your board. All commands run in an ESP-IDF PowerShell
session.

```powershell
# Optional: review the configuration (display backend, pins, brightness, log level)
idf.py menuconfig

# Build the firmware
idf.py build

# Check that the binary fits in the app partition
idf.py size

# Flash the firmware
idf.py -p COM3 flash

# Flash and open the serial monitor in one step
idf.py -p COM3 flash monitor

# Open the serial monitor only (exit with Ctrl+])
idf.py -p COM3 monitor

# Erase the whole flash chip (removes NVS configuration too)
idf.py -p COM3 erase-flash

# Set the target again (only after switching targets; deletes sdkconfig and build\)
idf.py set-target esp32
```

### Building the OLED variant

Use a separate build directory so the default LED matrix build stays untouched:

```powershell
idf.py -B build_oled -D SDKCONFIG=build_oled\sdkconfig -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.oled" build
idf.py -B build_oled -p COM3 flash
```

### Notes

- `sdkconfig.defaults` provides all required settings. A generated `sdkconfig` takes precedence
  over it, so delete `sdkconfig` after pulling display-related changes and rebuild.
- The first flash writes the firmware to the `app0` partition. On first boot the values from
  `secrets.h` are written to the NVS namespace `kronos_cfg`.
- To change configuration later, edit `secrets.h`, then run `idf.py build` and `idf.py -p COM3 flash`.

## Expected behavior

Within about five seconds of boot, the serial monitor shows the Wi-Fi connection, the SNTP sync,
and the first weather update. The LED matrix shows the date, weekday, time with seconds,
temperature, weather icon, and a status icon (`no sync`, `no wifi`, `no wx`, `stale` or `synced`).

For troubleshooting, see the table in [docs/deployment.md](docs/deployment.md#troubleshooting).

## Project layout

```text
main/         Application entry point, payload and status builders, secrets.h (gitignored)
components/   Firmware modules: app_config, app_state, display, ambient_light, wifi_manager,
              time_sync, weather_service, error_handler
docs/         Architecture, deployment, RGB matrix wiring, modules and testing documentation
design/       Screen design reference
python_screen_sample/  Raspberry Pi Pico CircuitPython sample for the same panel
tools/        Helper scripts (for example gen_assets.py for display fonts and icons)
tests/        Test sources
```

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE).
