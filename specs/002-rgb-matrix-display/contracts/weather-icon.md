# Contract: Weather Icon Code & Shared State

**Branch**: `002-rgb-matrix-display` | **Date**: 2026-11-26

Extends `specs/001-mvp-clock/contracts/weather-api.md`. No change to the request (URL,
units, API key, TLS).

## Response mapping (addition)

| OpenWeather field | Internal field | Rule |
|-------------------|----------------|------|
| `current.weather[0].icon` | `weather_data_t.current_icon_code` | String, e.g. `"10n"`. Copied if it is a JSON string with length 1–3; otherwise stored as `""` and a warning is logged. A missing/invalid icon does **not** make `weather_parse()` fail. |

Example (fragment): `"weather":[{"id":801,"main":"Clouds","description":"few clouds","icon":"02d"}]`
→ `current_condition_code = 801`, `current_icon_code = "02d"`.

## Validation contract (display side)

`display_icon_index(code)` accepts exactly: two digits from {01,02,03,04,09,10,11,13,50}
followed by `d` or `n` (18 codes). Everything else (empty, wrong length, other suffix, path
separators, non-ASCII) → `-1` → blank icon area + one WARN per distinct code.

## `weather_parse()` guarantees (unchanged + one addition)

- On failure `*out` is not modified (previous snapshot, including icon code, retained).
- On success `current_icon_code` is always NUL-terminated within `WEATHER_ICON_CODE_LEN`.

## Test vectors (host)

| Input `icon` value | Stored | Display index |
|--------------------|--------|---------------|
| `"01d"` | `01d` | 0 |
| `"50n"` | `50n` | 17 |
| `"99x"` | `99x` | -1 |
| `"../x"` (too long/invalid) | `""` | -1 |
| missing | `""` | -1 |
| `1` (number) | `""` | -1 |
