/* brightness_ctrl.c — light reading to display brightness (pure logic, see brightness_ctrl.h).
 *
 * Purpose : squared mapping, exponential smoothing, dead-band and fault fallback.
 * Tasks   : 003-dynamic-brightness T014, T019, T022, T028.
 */

#include "brightness_ctrl.h"

#include <stddef.h>
static int clamp_mv(int mv)
{
    if (mv < 0) {
        return 0;
    }
    return mv > BRIGHTNESS_MV_FULL_SCALE ? BRIGHTNESS_MV_FULL_SCALE : mv;
}

bool brightness_cfg_valid(const brightness_cfg_t *cfg)
{
    return cfg != NULL
        && cfg->min_level >= 1
        && cfg->min_level <= cfg->max_level
        && cfg->fallback_level >= 1
        && cfg->dark_mv < cfg->bright_mv
        && cfg->bright_mv <= BRIGHTNESS_MV_FULL_SCALE
        && cfg->alpha_q8 >= 1
        && cfg->alpha_q8 <= 256;
}

uint8_t brightness_ctrl_map(const brightness_cfg_t *cfg, int mv)
{
    if (mv <= (int)cfg->dark_mv) {
        return cfg->min_level;
    }
    if (mv >= (int)cfg->bright_mv) {
        return cfg->max_level;
    }
    uint32_t span = (uint32_t)(cfg->bright_mv - cfg->dark_mv);
    uint32_t t_q16 = ((uint32_t)(mv - cfg->dark_mv) << 16) / span;
    uint32_t sq_q16 = (uint32_t)(((uint64_t)t_q16 * t_q16) >> 16);
    uint32_t add = ((uint32_t)(cfg->max_level - cfg->min_level) * sq_q16) >> 16;
    return (uint8_t)(cfg->min_level + add);
}

void brightness_ctrl_init(brightness_ctrl_t *c, const brightness_cfg_t *cfg)
{
    c->cfg = *cfg;
    c->filtered_q8 = 0;
    c->bad_run = 0;
    c->good_run = 0;
    c->level = cfg->fallback_level;
    c->seeded = false;
    c->fault = false;
}

uint8_t brightness_ctrl_level(const brightness_ctrl_t *c)
{
    return c->level;
}

/* Change the level and report whether it differs from the previous one. */
static unsigned set_level(brightness_ctrl_t *c, uint8_t level)
{
    if (level == c->level) {
        return BRIGHTNESS_EVT_NONE;
    }
    c->level = level;
    return BRIGHTNESS_EVT_LEVEL_CHANGED;
}

/* A failed read: after BRIGHTNESS_FAULT_AFTER in a row, fall back to the fixed level. */
static unsigned on_failed_read(brightness_ctrl_t *c)
{
    c->good_run = 0;
    if (c->bad_run < UINT16_MAX) {
        c->bad_run++;
    }
    if (c->fault || c->bad_run < BRIGHTNESS_FAULT_AFTER) {
        return BRIGHTNESS_EVT_NONE;
    }
    c->fault = true;
    return BRIGHTNESS_EVT_FAULT_ENTERED | set_level(c, c->cfg.fallback_level);
}

/* A good read while faulty counts towards recovery; returns true once recovered. */
static bool recovered(brightness_ctrl_t *c)
{
    c->good_run++;
    if (c->good_run < BRIGHTNESS_RECOVER_AFTER) {
        return false;
    }
    c->fault = false;
    c->good_run = 0;
    c->seeded = false;   /* the next sample re-seeds the filter, no ramp from the old value */
    return true;
}

static unsigned track(brightness_ctrl_t *c, int mv)
{
    int32_t sample_q8 = (int32_t)mv << 8;

    if (!c->seeded) {
        c->seeded = true;
        c->filtered_q8 = (uint32_t)sample_q8;
        return set_level(c, brightness_ctrl_map(&c->cfg, mv));
    }

    int32_t diff = sample_q8 - (int32_t)c->filtered_q8;
    c->filtered_q8 = (uint32_t)((int32_t)c->filtered_q8 + (diff * (int32_t)c->cfg.alpha_q8) / 256);

    uint8_t target = brightness_ctrl_map(&c->cfg, (int)(c->filtered_q8 >> 8));
    int step = (int)target - (int)c->level;
    if (step < 0) {
        step = -step;
    }
    bool at_limit = target == c->cfg.min_level || target == c->cfg.max_level;
    if (step >= BRIGHTNESS_DEADBAND || (at_limit && step > 0)) {
        return set_level(c, target);
    }
    return BRIGHTNESS_EVT_NONE;
}

unsigned brightness_ctrl_update(brightness_ctrl_t *c, bool ok, int mv)
{
    if (!ok) {
        return on_failed_read(c);
    }
    c->bad_run = 0;

    unsigned events = BRIGHTNESS_EVT_NONE;
    if (c->fault) {
        if (!recovered(c)) {
            return BRIGHTNESS_EVT_NONE;
        }
        events |= BRIGHTNESS_EVT_FAULT_CLEARED;
    }
    return events | track(c, clamp_mv(mv));
}
