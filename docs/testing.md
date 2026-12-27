# Testing Guide: Kronos MVP

**Version**: 0.1.0

Two test tiers: **host unit tests** (no hardware, runs on any dev machine) and
**on-device integration tests** (requires ESP32 + USB cable).

All host tests MUST pass before flashing any firmware.

---

## Prerequisites

### Host Tests

#### CMake ≥ 3.16

**Check:**
```bash
cmake --version
```
Expected output: `cmake version 3.16.x` or higher.

**Install if missing:**

| Platform | Command |
|---|---|
| Windows (winget) | `winget install Kitware.CMake` |
| Windows (choco) | `choco install cmake` |
| macOS (Homebrew) | `brew install cmake` |
| Ubuntu / Debian | `sudo apt install cmake` |
| Fedora / RHEL | `sudo dnf install cmake` |

After installing on Windows, restart your terminal so `cmake` is on `PATH`.

#### C Compiler

**Check:**
```bash
# gcc (Linux / macOS / MinGW)
gcc --version

# clang (macOS / Linux)
clang --version

# MSVC (Windows — run from a Developer Command Prompt)
cl
```

**Install if missing:**

| Platform | Steps |
|---|---|
| Windows (MSVC) | Install [Visual Studio Build Tools](https://aka.ms/vs/17/release/vs_BuildTools.exe); select **"Desktop development with C++"** workload |
| Windows (MinGW via winget) | `winget install GnuWin32.Gcc` then add the `bin` folder to `PATH` |
| Windows (MinGW via MSYS2) | Install [MSYS2](https://www.msys2.org/), then run `pacman -S mingw-w64-ucrt-x86_64-gcc` |
| macOS | `xcode-select --install` (installs `clang`), or `brew install gcc` |
| Ubuntu / Debian | `sudo apt install build-essential` |
| Fedora / RHEL | `sudo dnf groupinstall "Development Tools"` |

### On-Device Tests

#### ESP-IDF v5.x

**Check** (in the **ESP-IDF Terminal** — see note below):
```bash
idf.py --version
```
Expected output: `ESP-IDF v5.x.x`.

> **Windows:** `idf.py` requires an activated ESP-IDF environment. Always run it from the **ESP-IDF Terminal**, opened via the VS Code Command Palette: **`ESP-IDF: Open ESP-IDF Terminal`**. Running it in a plain PowerShell or CMD window will cause the command to flash and disappear with no output.

**Install if missing:**  
Follow the official [ESP-IDF Get Started guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/) for your platform. The recommended method is the [VS Code ESP-IDF extension](https://marketplace.visualstudio.com/items?itemName=espressif.esp-idf-extension), which handles the full toolchain setup through a guided wizard.

#### Hardware

- ESP32-WROOM-32 connected via USB
- Serial port identified:
  - **Linux:** `ls /dev/ttyUSB*` — typically `/dev/ttyUSB0`
  - **macOS:** `ls /dev/cu.usbserial*` — typically `/dev/cu.usbserial-0001`
  - **Windows:** Open **Device Manager → Ports (COM & LPT)** — typically `COM3` or `COM4`

  If the port is not detected, install the [CP210x USB-to-UART driver](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) (most ESP32 dev boards use this chip).

---

## Host Unit Tests

Host tests compile and run on the development machine with no ESP32 required.
They cover the host-testable modules: `weather_parser`, `time_format`,
`app_config_validate`, the status/payload builders in `main/`, and the LED matrix display
logic (`display_format`, canvas, font renderer, layout, `display_matrix`, generated assets).

### Setup and Run

```powershell
# From repo root
cd tests\host
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug      # --config is needed for Visual Studio generators

# Run (Visual Studio generator puts the exe in build\Debug; MinGW / Make in build)
.\build\Debug\host_tests.exe
```

`tests\host\run_tests.bat` does the same with MinGW GCC. The generated
`tests\host\build\matrix_render.bmp` is a rendering of the sample screen for visual review; the
test run also reports how many pixels differ from `python_screen_sample\main_screen.bmp`
(informational only — the final look is judged on the real panel).

### Expected Output

All tests must report `PASS` and the summary must show `0 Failures`:

```
-----------------------
97 Tests 0 Failures 0 Ignored
OK
```

### Host Test Source Layout

```
tests/host/
├── CMakeLists.txt          # Standalone CMake project; links platform-agnostic .c files
├── CMakePresets.json
├── host_stubs.h            # Minimal stubs: esp_err_t, ESP_OK, ESP_LOGI/W/E no-ops
├── test_main.c             # Unity runner: calls all test suite runners
├── test_weather_parser.c   # weather_parse(), including the icon code
├── test_time_format.c      # time_format_hms() / time_format_date()
├── test_app_config.c       # app_config_validate()
├── test_status_builder.c   # build_status_string() and build_status_indicator()
├── test_payload_builder.c  # build_display_payload(): time, weather state, icon, status
├── test_display_format.c   # date/weekday/time/temperature strings, display_icon_index()
├── test_matrix_render.c    # canvas, fonts, generated assets, layout and dirty rectangles
├── test_display_matrix.c   # display_init failure handling, blits per render, brightness (stub panel)
└── test_brightness_ctrl.c  # ambient light controller: mapping, smoothing, config validity, faults
```

The CMake project links only platform-agnostic source files (no ESP-IDF headers):

- `components/weather_service/weather_parser.c`
- `components/time_sync/time_format.c`
- `components/app_config/app_config.c` (validation path only)
- `main/status_builder.c`, `main/payload_builder.c`
- `components/display/display_format.c`
- `components/display/matrix/{canvas,font,layout,display_matrix}.c` and `matrix/assets/*.c`
- `components/ambient_light/brightness_ctrl.c` (the ADC and task code is verified on hardware)

`panel_hub75.cpp` (the only file that touches the HUB75 driver) is not built on the host;
`test_display_matrix.c` supplies a stub panel instead.

Platform guards (`#ifdef HOST_BUILD`, `#ifdef ESP_PLATFORM`) prevent any ESP32-specific code from
being compiled on the host. The `HOST_BUILD=1` preprocessor definition is set by `CMakeLists.txt`.

---

## On-Device Integration Tests

Integration tests run directly on the ESP32 and verify platform-dependent init paths.

### Running Tests

> **Windows:** Run the commands below from the **ESP-IDF Terminal** (`ESP-IDF: Open ESP-IDF Terminal` in the Command Palette). Replace `/dev/ttyUSB0` with your COM port (e.g., `COM10`).

Each test is a standalone ESP-IDF project — navigate into it, then build, flash, and monitor:

```bash
# Replace /dev/ttyUSB0 with your port (e.g., COM10 on Windows)
cd tests/integration/test_wifi_manager
idf.py build flash monitor -p /dev/ttyUSB0
```

Repeat for each test project:

```
tests/integration/test_wifi_manager
tests/integration/test_time_sync
tests/integration/test_weather_service
tests/integration/test_display
tests/integration/test_app_state
tests/integration/test_error_handler
```

Press **Ctrl+]** to exit the serial monitor after reading the result.

See [Hardware](#hardware) in Prerequisites for how to identify your serial port.

### Expected Serial Output

Each test run ends with a Unity summary line in the serial monitor:

```
-----------------------
N Tests 0 Failures 0 Ignored
OK
```

### What Each Integration Test Verifies

| Test project | Verifies |
|---|---|
| `test_wifi_manager` | `wifi_manager_init()` returns `ESP_OK` for a valid `device_config_t` |
| `test_time_sync` | `time_sync_init()` returns `ESP_OK`; initial state is `TIME_STATE_NOT_SYNCED` |
| `test_weather_service` | `weather_service_init()` returns `ESP_OK`; initial `freshness` is `WEATHER_UNAVAILABLE` |
| `test_display` | `display_init()` returns `ESP_OK`; splash screen appears; no crash |
| `test_app_state` | `app_state_init()` returns `ESP_OK`; `try_read` returns zero-initialised state |
| `test_error_handler` | `error_handler_warn()` completes without triggering `esp_restart()` |

---

## Validation Checklist

Run through these before considering the firmware release-ready:

- [ ] All host unit tests pass (`host_tests` returns `OK`)
- [ ] Firmware builds without warnings (`idf.py build`)
- [ ] Firmware boots and displays correct time (quickstart Scenario 2)
- [ ] Time updates every second; no freeze during weather fetch (Scenario 3)
- [ ] Wi-Fi outage recovery works without reboot (Scenario 4)
- [ ] Invalid API key shows `"Weather N/A"` (Scenario 5)
- [ ] All seven status states display correct footer text (Scenario 6)
- [ ] All on-device integration tests pass (Scenario 7)
- [ ] `git grep -rn "wifi_password\|api_key" -- '*.c' '*.h'` returns no credential values

See [quickstart.md](../specs/001-mvp-clock/quickstart.md) for step-by-step instructions
for each scenario.
