# Deployment Guide: Kronos MVP

**Version**: 0.1.0 | **Target**: ESP32-WROOM-32 | **Framework**: ESP-IDF v5.x

---

## Prerequisites

- ESP-IDF v5.x installed and **activated in the current PowerShell window**:
  `. C:\Users\<you>\esp\v5.5\esp-idf\export.ps1` (or use the *ESP-IDF PowerShell* shortcut / VS Code's
  ESP-IDF terminal). Without activation, Windows opens `idf.py` in a separate console that closes
  immediately.
- ESP32-WROOM-32 connected via USB
- Serial port identified (e.g., `/dev/ttyUSB0` on Linux, `COM3` on Windows)
- OpenWeatherMap account with a One Call 3.0 API key

---

## Step 1 — Configure Secrets

Copy the example secrets file and fill in your values:

```bash
cp main/secrets.h.example main/secrets.h
```

Edit `main/secrets.h`:

```c
#define CONFIG_WIFI_SSID        "YourNetworkName"
#define CONFIG_WIFI_PASSWORD    "YourWifiPassword"
#define CONFIG_OWM_API_KEY      "your-openweathermap-api-key"
#define CONFIG_WEATHER_LOCATION "lat=51.5074&lon=-0.1278"   /* latitude,longitude */
#define CONFIG_TZ_POSIX         "GMT0BST,M3.5.0/1,M10.5.0" /* POSIX TZ string */
```

Find your POSIX TZ string at [https://github.com/nayarsystems/posix_tz_db] or use
`timedatectl list-timezones` on Linux.

> **Security**: `main/secrets.h` is listed in `.gitignore` and must never be committed.
> Verify with `git status` before any commit.

---

## Step 2 — Set Target

```bash
idf.py set-target esp32
```

This configures the build for the ESP32-WROOM-32 (Xtensa LX6 dual-core). The repository already
targets `esp32` (see `dependencies.lock`), so this step is only needed after switching targets;
note that it deletes `sdkconfig` and `build\`.

---

## Step 3 — Review Build Configuration (Optional)

```powershell
idf.py menuconfig
```

Key settings to review:

| Menu path | Setting | Default |
|---|---|---|
| Kronos Display → Display backend | LED matrix or OLED (exactly one per build) | LED matrix |
| Kronos Display → LED matrix | Rotation, brightness, GPIO pins (see `docs/RGB-matrix.md`) | 180°, 255, table in `docs/RGB-matrix.md` |
| Kronos Ambient Light | Dynamic brightness from a photo resistor: enable, min/max level, dark/bright thresholds, response time, GPIO, orientation (see `docs/RGB-matrix.md`) | on, 8..255, 150/1500 mV, 1000 ms, GPIO34 |
| Component config → HUB75 RGB LED Matrix Driver → Panel Settings | Bit depth | 6 (`CONFIG_HUB75_BIT_DEPTH_6`) |
| Component config → ESP System Settings → Log output | Default log level | `INFO` |
| Component config → mbedTLS | Certificate bundle | Full (required for OWM HTTPS) |

`sdkconfig.defaults` pre-populates all required values. `menuconfig` is only needed if
you are changing the display backend, pins, rotation or log verbosity.

> **Note**: a previously generated `sdkconfig` takes precedence over `sdkconfig.defaults`.
> After pulling display-related changes delete `sdkconfig` (it is not tracked) and rebuild so the
> new defaults apply.

### Display selection

The LED matrix is the default. To build the OLED variant instead, use a separate build directory
and sdkconfig so the default build stays untouched:

```powershell
idf.py -B build_oled -D SDKCONFIG=build_oled\sdkconfig -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.oled" build
```

`CONFIG_KRONOS_DISPLAY_OLED=y` in `build_oled\sdkconfig` confirms the selection, and only the
SSD1306 component is linked. For the OLED, I2C pins come from `CONFIG_I2C_SDA_GPIO` /
`CONFIG_I2C_SCL_GPIO` (21 / 22).

### Regenerating display assets

The LED matrix fonts and icons are generated from `python_screen_sample\fonts` and
`python_screen_sample\images` and committed under `components\display\matrix\assets\`. Re-run the
generator only when those sources change (Python 3, standard library only):

```powershell
python tools\gen_assets.py `
    --fonts python_screen_sample\fonts `
    --images python_screen_sample\images `
    --out components\display\matrix\assets
```

---

## Step 4 — Build

```powershell
idf.py build
```

Verify with `idf.py size` that the binary fits within the `app0` partition (1792 KB).

**Measured size** (LED matrix backend, ESP-IDF 5.5, default `sdkconfig.defaults`):
`kronos_firmware.bin` = 0x1034B0 bytes (≈ 1.01 MB); the smallest app partition is 0x1C0000 bytes,
so 0xBCB50 bytes (42 %) remain free.

---

## Step 5 — Flash

```bash
idf.py -p /dev/ttyUSB0 flash
```

Replace `/dev/ttyUSB0` with the correct serial port for your system (e.g., `COM3` on
Windows). The first flash writes:
- Firmware to `app0` partition
- `secrets.h` values to NVS namespace `kronos_cfg` on first boot

---

## Step 6 — Monitor

```bash
idf.py -p /dev/ttyUSB0 monitor
```

**Expected serial output within 5 seconds of boot**:

```
I (xxx) KRONOS: Booting Kronos v0.1.0
I (xxx) APP_CONFIG: Config loaded from NVS
I (xxx) WIFI_MANAGER: Connecting to 'YourNetworkName'...
I (xxx) WIFI_MANAGER: Connected. IP: 192.168.x.x
I (xxx) TIME_SYNC: SNTP sync started (server: pool.ntp.org)
I (xxx) TIME_SYNC: Time synchronized. Drift: -0.12 s
I (xxx) WEATHER_SERVICE: Fetching weather from api.openweathermap.org
I (xxx) WEATHER_SERVICE: Parse OK. Temp=21.5 Condition=801
I (xxx) display: LED matrix initialised (64x64, rot=180, depth=6, free_int=... largest=...)
I (xxx) display: first full render ... ms after display_init
I (xxx) WEATHER_SERVICE: Weather updated: 21.5°  few clouds  icon=02d  (6 forecast slots)
```

**Expected display (LED matrix)**: date, weekday, `HH:MM` with `:SS`, temperature, weather icon
and the status icon with its label (`no sync` → `no wifi` / `no wx` / `stale` → `synced`), laid out
as in `python_screen_sample\main_screen.bmp`.

**Expected display (OLED build)**:
```
14:32:07
Sun 03 Aug
21°C  Few clouds
15:00  21°C  Few clouds
16:00  19°C  Clouds
17:00  18°C  Rain
Synced
```

Press `Ctrl+]` to exit the monitor.

---

## Updating Configuration (NVS)

After initial flash, configuration is stored in NVS and persists across reboots and OTA
updates. To change a value without reflashing the full firmware:

1. Edit `main/secrets.h` with the new values.
2. Rebuild and reflash: `idf.py build && idf.py -p /dev/ttyUSB0 flash`
3. On next boot `app_config_load()` will detect changed compile-time values and write
   them to NVS.

Alternatively, use the ESP-IDF NVS partition tool (`nvs_partition_gen.py`) to flash only
the NVS partition if you want to avoid reflashing the firmware image.

---

## OTA Update Path

The partition layout includes two app partitions (`app0` / `app1`) and an `otadata`
partition, enabling dual-OTA updates:

```
app0   0x10000   1792 KB   ota_0   ← active after first flash
app1   0x1D0000  1792 KB   ota_1   ← target for first OTA update
otadata 0x390000   8 KB   ota     ← tracks which partition is active
```

To perform an OTA update:
1. Build the new firmware image.
2. Host the `.bin` file on an HTTPS server accessible by the device.
3. Trigger the OTA update via the firmware's OTA update mechanism (see `esp_https_ota`
   documentation for implementation details — out of scope for MVP v0.1.0).

NVS data (configuration) is preserved across OTA updates because the NVS partition is
separate from both app partitions.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Display blank after boot | LED matrix: wiring, common GND or 5 V supply; OLED: I2C wiring or pin config | LED matrix: check `docs/RGB-matrix.md` and the `panel_init failed` log line, try the FM6126A pre-init (T044) if the panel stays dark; OLED: check SDA/SCL |
| Wrong/garbled colours or rows on the LED matrix | Swapped R/G/B or address pins | Compare the pin table in `docs/RGB-matrix.md` with `menuconfig` → Panel GPIO pins |
| Weather icon area is empty | Unknown icon code or weather unavailable | Check the `unknown icon code` warning in the serial log |
| `"Wi-Fi: connecting"` never clears | Wrong SSID/password | Re-check `secrets.h` and reflash |
| `"Weather N/A"` | Invalid or missing API key | Verify `CONFIG_OWM_API_KEY` in `secrets.h` |
| `"Time: syncing"` persists | NTP server unreachable | Confirm internet access; default server is `pool.ntp.org` |
| Build fails with missing header | `secrets.h` not created | Run `cp main/secrets.h.example main/secrets.h` |
| Flash fails | Wrong serial port | Check `idf.py -p <port>` argument; `dmesg` on Linux to find port |
