# Data Model: Dynamic Display Brightness

All state is static (no heap), owned by the `ambient_light` component. Nothing is persisted.

## BrightnessPolicy (`brightness_cfg_t`, compile-time)

Built once from Kconfig in `ambient_light.c`; tests build it by hand.

| Field | Type | Rule | Kconfig source |
|-------|------|------|----------------|
| `min_level` | `uint8_t` | 1 ≤ min ≤ max ≤ 255 | `KRONOS_AUTO_BRIGHTNESS_MIN` |
| `max_level` | `uint8_t` | ≤ 255 | `KRONOS_AUTO_BRIGHTNESS_MAX` |
| `fallback_level` | `uint8_t` | 1..255, level used on fault | `KRONOS_MATRIX_BRIGHTNESS` |
| `dark_mv` | `uint16_t` | 0 ≤ dark < bright | `KRONOS_LIGHT_DARK_MV` |
| `bright_mv` | `uint16_t` | ≤ 3100 | `KRONOS_LIGHT_BRIGHT_MV` |
| `alpha_q8` | `uint16_t` | 1..256, derived: `256*50/(response_ms+50)` | `KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS` |
| `deadband` | `uint8_t` | 2 (constant `BRIGHTNESS_DEADBAND`) | none |
| `fault_after` / `recover_after` | `uint16_t` | 20 / 20 samples (constants) | none |

Validation: `brightness_cfg_valid()` returns false for violated rules (used by tests; the build uses
the same rules via `#error`). Sensor pin and inverted flag belong to the ADC adapter, not the policy.

## AmbientReading (transient)

| Field | Type | Meaning |
|-------|------|---------|
| `mv` | `int` | calibrated pin voltage after the inversion step, 0..3100 |
| `ok` | `bool` | false when the ADC read failed |

## BrightnessState (`brightness_ctrl_t`, one instance)

| Field | Type | Meaning |
|-------|------|---------|
| `filtered_q8` | `uint32_t` | EMA of `mv`, in Q8 (mv × 256) |
| `level` | `uint8_t` | level most recently *applied* to the display (always `min..max` or the fallback) |
| `seeded` | `bool` | false until the first valid sample |
| `fault` | `bool` | true while in the fault state |
| `bad_run` / `good_run` | `uint16_t` | consecutive failed / good reads |

## State transitions

```text
        first ok sample                  bad_run >= 20
 [UNSEEDED] ───────────► [TRACKING] ─────────────────────► [FAULT]
   (level = fallback)     level follows target               level = fallback
                              ▲                                   │
                              └──────── good_run >= 20 ───────────┘
                                   (filter re-seeded)
```

- **TRACKING**: each sample updates the EMA; `target = map(filtered)`. The level is replaced by `target`
  when `|target - level| >= 2`, or when `target` is `min`/`max`. `brightness_ctrl_update()` reports
  whether the level changed so the caller invokes the apply callback only then.
- **FAULT**: the level is `fallback_level`; the update returns a one-shot `fault_entered` /
  `fault_cleared` event so the caller can log it exactly once.
- The first valid sample seeds the filter with the sample itself and sets the level to its target (no ramp).

## Mapping function

`brightness_ctrl_map(const brightness_cfg_t *cfg, int mv) -> uint8_t`:

```text
t_q16 = clamp((mv - dark_mv) << 16 / (bright_mv - dark_mv), 0, 65536)
sq    = (t_q16 * t_q16) >> 16
level = min_level + ((max_level - min_level) * sq) >> 16
```

Properties checked by tests: monotonic non-decreasing in `mv`; `map(<=dark) == min`;
`map(>=bright) == max`; always within `[min, max]`; no overflow at `mv` = 0 and 3100.

## Relationships

- `BrightnessPolicy` → used by → `BrightnessState` (every update).
- `ambient_light` task → produces `AmbientReading` (via `light_sensor`) → feeds `BrightnessState`.
- On a level change: task → apply callback (`display_set_brightness`) → `panel_set_brightness` →
  `Hub75Driver::set_brightness` (under the panel mutex).
