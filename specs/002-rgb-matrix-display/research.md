# Research: RGB LED Matrix Display with Live Time and Weather

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26

All `NEEDS CLARIFICATION` items from the spec/Technical Context are resolved below. Items
marked **Verify on hardware** are decisions that cannot be proven on a host and have an
explicit check in [quickstart.md](quickstart.md).

---

## R1 — HUB75 panel driver for ESP32 (ESP-IDF)

- **Decision**: Use the `esphome/esp-hub75` component (v0.4.0, registry, MIT) in ESP-IDF mode.
  Config: `panel_width=64`, `panel_height=64`, `scan_wiring=STANDARD_TWO_SCAN` (1/32 scan,
  5 address lines), `shift_driver=FM6126A`, `row_decoder=BINARY`, `rotation=ROTATE_180`.
- **Rationale**: Native ESP-IDF component (the project is ESP-IDF, not Arduino); ESP32 I2S
  DMA continuous refresh needs no CPU/task (satisfies FR-017, Principle I/IV); supports
  FM6126A init, rotation, 4–12-bit depth, brightness; ESP-IDF ≥ 4.4 (project is 5.5.0).
- **Mapping from the Python sample**: `rgbmatrix.RGBMatrix(width=64, height=64,
  bit_depth=6, rgb_pins=[R1,G1,B1,R2,G2,B2], addr_pins=[A,B,C,D,E], clock/latch/oe,
  serpentine, doublebuffer)` + `rotation=180` → the config above. The sample's manual
  `c12`/`c13` loops (12 and 13 latch pulses with all RGB lines high) are the well-known
  **FM6126A** register initialization; the driver performs it when `shift_driver=FM6126A`
  (FR-002). **Verify on hardware**: if the panel stays dark/dim, port the two loops as a
  GPIO bit-bang `panel_pre_init()` run before `driver.begin()` (fallback kept in the task
  list, not built unless needed).
- **Alternatives considered**:
  - `mrcodetastic/ESP32-HUB75-MatrixPanel-DMA` — mature, but an Arduino-first C++ library
    with Adafruit-GFX; pulls the Arduino component into a pure ESP-IDF project.
  - Own bit-banged GPIO driver (a direct port of the sample) — CPU-bound, visible flicker
    under Wi-Fi/TLS load; violates FR-016/FR-017.
  - CircuitPython-on-ESP32 — rejects the existing C firmware; out of scope.

## R2 — Panel configuration values

- **Decision**: 6-bit color depth (same as sample), set via `CONFIG_HUB75_BIT_DEPTH_6=y` in
  `sdkconfig.defaults` (a driver Kconfig choice that sets `CONFIG_HUB75_BIT_DEPTH=6`; compile-time only in the driver); single buffer (`double_buffer=false`);
  CIE 1931 gamma left at the driver default; brightness constant from Kconfig (default 255,
  scaled by driver) — runtime brightness control is out of scope.
- **Rationale**: Double buffering would need ~2× DMA RAM and a full redraw per frame; with
  a shadow canvas and dirty-rect blits (R6) a single buffer is tear-free enough for a clock.
- **Alternatives**: Double buffer + full redraw each second — rejected (RAM, FR-016).

## R3 — ESP32 GPIO assignment

- **Constraints**: avoid flash pins (6–11), input-only pins (34–39), UART0 (1, 3), and
  strapping pins (0, 2, 12, 15) because strapping levels at reset can break boot (GPIO12
  selects flash voltage). The OLED I2C pins (21/22) are free when the OLED backend is not
  built, but are left unused by the matrix defaults so both wirings can coexist on a bench.
- **Decision (Kconfig defaults, all overridable — FR-019)**:

| Signal | Ribbon pin (docs/RGB-matrix.md) | Pico GPIO (sample) | ESP32 GPIO |
|--------|---------------------------------|--------------------|-----------|
| R1 | 0 Brown | GP2 | 25 |
| G1 | 1 Red | GP3 | 26 |
| B1 | 2 Orange | GP4 | 27 |
| R2 | 4 Green | GP5 | 14 |
| G2 | 5 Blue | GP8 | 32 |
| B2 | 6 Purple | GP9 | 13 |
| A (LA) | 8 White | GP10 | 23 |
| B (LB) | 9 Black | GP16 | 19 |
| C (LC) | 10 Brown | GP18 | 5 |
| D (LD) | 11 Red | GP20 | 17 |
| E (ribbon "LE") | 7 Gray | GP22 | 18 |
| CLK | 12 Orange | GP11 | 16 |
| LAT | 13 Yellow | GP12 | 4 |
| OE (ribbon "CE") | 14 Green | GP13 | 33 |
| GND | 3 Yellow, 15 Blue | GND | GND (common with panel PSU) |

  Note: in the sample's `addr_pins` the ribbon "LE" line is address line **E** (needed for
  64 rows), not a latch; the real latch is "LAT". `docs/RGB-matrix.md` will be updated with
  this clarification and the ESP32 column. Level shifting: ESP32 3.3 V outputs normally
  drive HUB75 inputs directly (as the Pico's 3.3 V did); **Verify on hardware**.

## R4 — Fonts and "same algorithms"

- **Decision**: Reuse the sample's BDF fonts (`4x6`, `6x9`, `6x12`, `9x18B`, `10x20`) as the
  single source of glyphs. A dev-time Python tool (`tools/gen_assets.py`) converts a **per-font
  character subset** into `const` C bitmaps; a small C renderer (`font.c`) decodes UTF-8 and
  draws glyphs onto the canvas. No runtime BDF parsing, no heap.
- **Glyph coverage** (verified in the sample files): all five fonts contain Cyrillic
  (`ENCODING 10xx`); `10x20`, `4x6`, `9x18B` contain `°` (U+00B0). Needed subsets:
  `6x12`: digits, `.`; `9x18B`: digits, `:`, `-`; `6x9`: digits, `:`, `-`, Cyrillic
  `ПНВТСРЧБ`; `10x20`: digits, `+`, `-`, `°`; `4x6`: full printable ASCII 0x20–0x7E (status
  labels and boot messages). Generator fails (non-zero exit) if a requested glyph is missing.
- **Rationale**: "Same libraries and algorithms" is interpreted as the same font/icon
  assets, layout, and the same compose-from-glyph-bitmaps approach as `adafruit_display_text`
  + `bitmap_font`; CircuitPython libraries cannot run on ESP-IDF C.
- **Alternatives considered**: LVGL (large footprint, config overhead, not needed for 9
  static fields); Adafruit GFX/U8g2 (different fonts → layout drift from reference).

## R5 — Pixel-exact layout and the reference image

- **Decision**: Field coordinates/colors come from the spec's *Reference Layout* table.
  Because `adafruit_display_text.Label` positions text by an anchor/baseline convention
  (the `y` values are not simple top-left coordinates), the renderer is calibrated
  against `python_screen_sample/main_screen.bmp` (a rough guide: `20.11.2026`, `ПТ`,
  `20:55 :43`, `+10°`, partly-cloudy icon, `synced`). The final image on the working
  Raspberry Pi panel differs slightly from that bitmap, and `design/main-screen-001.png` is a
  different, superseded layout (with a forecast row) — neither is a pixel-exact reference.
  Host tests therefore assert exact pixels only for static lines and field rectangles, and save
  a rendered BMP for human review; **final fidelity is judged visually** by comparing the
  ESP32 panel side by side with the Raspberry Pi panel (tasks T015, T022).
- **Right-aligned temperature**: the sample draws `+25°` (4 × 10 px) from x=25, i.e. up to the
  panel edge. Shorter values (`+5°`, `-7°`, `0°`) are **right-aligned to the same right edge**
  so the degree mark does not jump; the temperature field is fully cleared before each
  redraw. Valid range is −99…+99; outside it shows `--°`.
- **Status area**: icon 4×4 at (2,58), label at (8,60) in 4×6, gray `#666666`. Longest
  label `no wifi`/`no sync` = 7 chars × 4 px = 28 px ≤ 52 px available.

## R6 — Rendering model and flicker avoidance

- **Decision**: Keep a 64×64 RGB888 **canvas** (12 KB static) as the source of truth. Each
  field has a *last rendered* value cache. `display_render()`:
  1. compares payload fields with caches;
  2. for each changed field, clears its rectangle in the canvas, draws the new content
     (text/icon), and records the dirty rectangle;
  3. blits each dirty rectangle to the panel with one `draw_pixels` call (the panel shows
     either the old or the new field content — never a half-cleared field).
  Static elements (three separator lines) are drawn once at init and after
  `display_show_message()`.
- **Rationale**: Meets FR-016 (only changed fields) and FR-017 (no blocking: ≤ 64×64
  pixel copy, microseconds-to-ms), avoids double-buffer RAM cost, and makes the whole
  renderer host-testable.

## R7 — Build-time display selection (Clarification Q1)

- **Decision**: A Kconfig `choice` in `components/display/Kconfig.projbuild`:
  `KRONOS_DISPLAY_LED_MATRIX` (default) / `KRONOS_DISPLAY_OLED`. `CMakeLists.txt` picks
  backend **sources** with `if(CONFIG_...)`; the backend component (`esphome__esp-hub75` or
  `nopnop2002__ssd1306`) is linked with `idf_component_optional_requires` after
  `idf_component_register`, because `REQUIRES` cannot depend on `CONFIG_*` (requirements are
  read before the config is loaded). Fallback: both components as unconditional
  `PRIV_REQUIRES`, with only the selected backend's sources calling them. `display.h` is the
  single public header either way. `sdkconfig.defaults`
  sets `CONFIG_KRONOS_DISPLAY_LED_MATRIX=y`. `idf_component.yml` lists both managed
  dependencies (the component manager does not support Kconfig-conditional deps; unused
  component is not linked).
- **Alternatives**: Runtime selection / both displays at once — rejected by clarification
  (RAM, complexity).

## R8 — Memory and DMA budget (Principle I)

- **Facts**: esp-hub75 on ESP32/I2S ≈ 57 KB (8-bit, 64×64, single buffer) of internal DMA
  SRAM; 6-bit should be smaller (measure). Canvas 12 KB. Icon/font data is in flash. The
  existing firmware already runs TLS (weather) with a static response buffer.
- **Decisions**:
  - `display_init()` runs first in `app_main` (already the case), so the large contiguous
    DMA allocation happens before Wi-Fi/TLS fragment the heap.
  - Log `heap_caps_get_free_size(MALLOC_CAP_INTERNAL)` and `largest_free_block` after panel
    init and after the first successful weather fetch.
  - **Gate (Verify on hardware)**: weather HTTPS must still succeed with the matrix running
    and largest free internal block after init ≥ 60 KB (typical mbedTLS handshake need);
    if not, reduce bit depth to 5/4 or move to single-record TLS buffer settings.
- **Flash**: weather icons 18 × 24×24×3 = 31 104 B; status 3 × 48 B; fonts est. 20–40 KB;
  fits easily inside the 1.75 MB OTA slots (current app size to be re-checked with
  `idf.py size`).

## R9 — Icons as flash data keyed by icon code (FR-009, FR-011, FR-020)

- **Decision**: `tools/gen_assets.py` reads `python_screen_sample/images/*.bmp` (24-bit
  uncompressed, bottom-up, 24×24 weather / 4×4 status — verified) and emits
  `const uint8_t icon_<code>[] = {R,G,B,…}` (top-down RGB888) plus a table
  `{ "01d", pixels }…` and `status_{gray,yellow,green}`. `display_format` provides
  `display_icon_index(const char *code)` that validates against the table (exact match
  `NN[dn]` from the 18-code set) — the code is **never** used to build a path.
- **Rationale**: No filesystem/partition changes (the partition table has ~450 KB spare
  but a FS adds RAM, init, failure modes); fixed set of 18 known icons; RGB888 preserves the
  sample colors exactly and avoids a second conversion.
- **Alternatives**: SPIFFS/LittleFS with raw `.bmp` files (closest to sample, but extra
  partition, runtime BMP parser, failure paths); RGB565 (saves ~10 KB, loses color accuracy).

## R10 — Weather icon code in shared state and parser

- **Decision**: Add `char current_icon_code[WEATHER_ICON_CODE_LEN]` (`#define` = 4, e.g.
  `"01d"`) to `weather_data_t`. `weather_parser.c` copies `current.weather[0].icon` if it is a
  string; a missing or malformed icon does **not** reject the response (icon is cosmetic) —
  it stores an empty string and logs a warning. Validation against the 18-code set happens in
  `display_format` (single place), so the parser stays tolerant.
- **Rationale**: Keeps FR-013/014/015 of the MVP (parse failure retains old data) intact for
  critical fields, while FR-011 handles unknown icons at display time.
- **API note**: the MVP contract already says One Call 3.0 `current.weather[0]` carries `id`,
  `description` and `icon`; no URL/units change.

## R11 — Status indicator mapping (Clarifications Q2 + amendment)

- **Decision**: Add `build_status_indicator(const app_state_t *, status_indicator_t *)` to
  `main/status_builder.c` (keeps the existing OLED `build_status_string` untouched).
  Priority: not synced → gray `no sync`; synced & Wi-Fi not CONNECTED → yellow `no wifi`;
  weather UNAVAILABLE → yellow `no wx`; weather STALE → yellow `stale`; else green `synced`.
- **Note**: while Wi-Fi is `INIT/CONNECTING` and time was synced earlier, the label is
  `no wifi` (spec says "Wi-Fi down"); confirm in tasks that `CONNECTING` counts as down.

## R12 — Payload and who formats what

- **Decision**: `display_payload_t` (new portable header `display_payload.h`) carries raw
  values: `struct tm local_time`, `bool time_valid`, `float temperature`, `bool
  temperature_valid`, `char icon_code[4]`, `weather_freshness_t`-equivalent enum, status level
  + label; **plus** the legacy OLED string fields so `display_oled.c` is unchanged. All
  formatting for the matrix (date, weekday, time, temperature text, icon lookup) is done by
  pure functions in `display_format.c`, called by the matrix backend. `payload_builder.c`
  (in `main/`) converts `app_state_t` → payload, replacing the inline code in `clock_task`.
- **Weekday**: UTF-8 table indexed by `tm_wday` (`ВС ПН ВТ СР ЧТ ПТ СБ`), no locale.
- **Rounding**: `roundf` half away from zero; a result of `-0` prints `0°`.

## R13 — Boot / message screen on the matrix

- **Decision**: `display_show_message(line1, line2)` clears the canvas and draws the two
  strings in the 4×6 font (wrapped at 16 chars, up to 5 lines). After a message the next
  `display_render()` redraws the whole layout (static lines + all fields).
- **Rationale**: Constitution XI requires a startup screen with name/version/status within
  2 s; strings in `main.c` (`"Kronos v0.1.0"`, `"Connecting Wi-Fi..."`) fit with wrapping.

## R14 — Testing strategy

- Host (Unity, existing `tests/host`): `display_format` (date/weekday/time/temp text incl.
  `-0`, bounds, placeholders), icon-code validation (all 18 valid, bad forms rejected,
  path-traversal strings rejected), `build_status_indicator` (5 states + priority),
  `payload_builder`, parser icon cases (present / missing / malformed), canvas + font + layout
  (field rectangles, clipping, dim-gray stale color), rendered-sample BMP for visual review
  (not a pass/fail golden comparison; see R5).
- On-device: smoke checklist in quickstart (panel start-up, orientation, colors, transitions,
  heap gate, 1-hour soak).

## R15 — Risks

| Risk | Mitigation |
|------|-----------|
| Panel driver chip not FM6126A-compatible with the library init | Fallback `panel_pre_init()` bit-bang port of `c12`/`c13`; try `GENERIC` driver |
| DMA RAM vs TLS heap | R8 gate; reduce bit depth |
| ESP32 render differs from the Raspberry Pi panel | Exact tests for lines/rectangles; side-by-side visual comparison on hardware (T022); adjust position constants |
| 3.3 V logic on 5 V panel | Same as sample (Pico 3.3 V); add 74HCT245 level shifter if unstable |
| Wi-Fi radio noise / I2S timing interference | Driver is DMA-driven; soak test (quickstart V9) |
| Generated asset size | Per-font glyph subsets; measure with `idf.py size` |
