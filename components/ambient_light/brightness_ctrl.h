#pragma once

/* brightness_ctrl.h — pure-logic brightness controller (no ESP-IDF, host-testable).
 *
 * Purpose : turn a stream of light readings (millivolts) into a display brightness level:
 *           squared mapping between the dark and bright thresholds, exponential smoothing,
 *           a dead-band against flicker, and a fallback level while measurements fail.
 * Public  : brightness_cfg_valid(), brightness_ctrl_map(), brightness_ctrl_init(),
 *           brightness_ctrl_update(), brightness_ctrl_level().
 * Tasks   : 003-dynamic-brightness T003, T014, T019, T022, T028.
 */

#include <stdbool.h>
#include <stdint.h>

#define BRIGHTNESS_MV_FULL_SCALE  3100   /* upper end of the calibrated ADC range */
#define BRIGHTNESS_DEADBAND       2      /* minimum level step that is applied */
#define BRIGHTNESS_FAULT_AFTER    20     /* consecutive failed reads that start a fault */
#define BRIGHTNESS_RECOVER_AFTER  20     /* consecutive good reads that end a fault */

typedef struct {
    uint8_t  min_level;        /* 1..max_level, level in the dark */
    uint8_t  max_level;        /* max_level..255, level in bright light */
    uint8_t  fallback_level;   /* 1..255, level while the sensor is faulty */
    uint16_t dark_mv;          /* at or below: min_level */
    uint16_t bright_mv;        /* at or above: max_level; > dark_mv */
    uint16_t alpha_q8;         /* smoothing factor 1..256 (256 = no smoothing) */
} brightness_cfg_t;

typedef struct brightness_ctrl {
    brightness_cfg_t cfg;
    uint32_t         filtered_q8;   /* EMA of the reading, millivolts * 256 */
    uint16_t         bad_run;       /* consecutive failed reads */
    uint16_t         good_run;      /* consecutive good reads */
    uint8_t          level;         /* level most recently reported to the caller */
    bool             seeded;        /* a valid sample has initialised the filter */
    bool             fault;         /* in the fault state */
} brightness_ctrl_t;

typedef enum {
    BRIGHTNESS_EVT_NONE          = 0,
    BRIGHTNESS_EVT_LEVEL_CHANGED = 1,   /* level changed: apply brightness_ctrl_level() */
    BRIGHTNESS_EVT_FAULT_ENTERED = 2,   /* sensor declared faulty (reported once) */
    BRIGHTNESS_EVT_FAULT_CLEARED = 4,   /* sensor recovered (reported once) */
} brightness_evt_t;

/* True when the configuration satisfies every rule of the data model. */
bool brightness_cfg_valid(const brightness_cfg_t *cfg);

/* Level for a steady reading: min_level at or below dark_mv, max_level at or above bright_mv,
 * a squared (perceptual) curve in between. Always within [min_level, max_level]. */
uint8_t brightness_ctrl_map(const brightness_cfg_t *cfg, int mv);

/* Reset the controller; the level starts at the fallback level until the first valid sample. */
void brightness_ctrl_init(brightness_ctrl_t *c, const brightness_cfg_t *cfg);

/* Feed one sample. ok == false means the read failed (mv is ignored).
 * Returns a bitmask of brightness_evt_t. */
unsigned brightness_ctrl_update(brightness_ctrl_t *c, bool ok, int mv);

/* Level to apply to the display. */
uint8_t brightness_ctrl_level(const brightness_ctrl_t *c);
