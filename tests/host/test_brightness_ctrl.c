#include "unity.h"
#include <stdbool.h>
#include <stdint.h>
#include "brightness_ctrl.h"

/* Defaults of the Kconfig options: min 8, max 255, dark 150 mV, bright 1500 mV, 1 s response */
static brightness_cfg_t default_cfg(void)
{
    brightness_cfg_t cfg = {
        .min_level = 8, .max_level = 255, .fallback_level = 128,
        .dark_mv = 150, .bright_mv = 1500, .alpha_q8 = 12,
    };
    return cfg;
}

typedef struct {
    unsigned events;    /* OR of every returned event */
    int      changes;   /* number of LEVEL_CHANGED events */
} feed_result_t;

static feed_result_t feed(brightness_ctrl_t *c, bool ok, int mv, int n)
{
    feed_result_t r = { 0, 0 };
    for (int i = 0; i < n; i++) {
        unsigned e = brightness_ctrl_update(c, ok, mv);
        r.events |= e;
        if (e & BRIGHTNESS_EVT_LEVEL_CHANGED) {
            r.changes++;
        }
    }
    return r;
}

/* ── US1: mapping ─────────────────────────────────────────────────────── */

static void test_map_is_min_at_or_below_dark_and_max_at_or_above_bright(void)
{
    brightness_cfg_t cfg = default_cfg();
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_map(&cfg, 0));
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_map(&cfg, 150));
    TEST_ASSERT_EQUAL_UINT8(255, brightness_ctrl_map(&cfg, 1500));
    TEST_ASSERT_EQUAL_UINT8(255, brightness_ctrl_map(&cfg, 3100));
    TEST_ASSERT_EQUAL_UINT8(255, brightness_ctrl_map(&cfg, 100000));
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_map(&cfg, -50));
}

static void test_map_is_bounded_and_monotonic(void)
{
    brightness_cfg_t cfg = default_cfg();
    uint8_t prev = 0;
    for (int mv = 0; mv <= BRIGHTNESS_MV_FULL_SCALE; mv++) {
        uint8_t level = brightness_ctrl_map(&cfg, mv);
        TEST_ASSERT_TRUE(level >= cfg.min_level && level <= cfg.max_level);
        TEST_ASSERT_TRUE(level >= prev);
        prev = level;
    }
}

static void test_map_midpoint_is_below_linear_midpoint(void)
{
    brightness_cfg_t cfg = default_cfg();
    int mid_mv = (cfg.dark_mv + cfg.bright_mv) / 2;
    int linear = (cfg.min_level + cfg.max_level) / 2;
    TEST_ASSERT_LESS_THAN_INT(linear, brightness_ctrl_map(&cfg, mid_mv));
}

static void test_map_handles_equal_min_and_max(void)
{
    brightness_cfg_t cfg = default_cfg();
    cfg.min_level = 100;
    cfg.max_level = 100;
    TEST_ASSERT_EQUAL_UINT8(100, brightness_ctrl_map(&cfg, 0));
    TEST_ASSERT_EQUAL_UINT8(100, brightness_ctrl_map(&cfg, 800));
    TEST_ASSERT_EQUAL_UINT8(100, brightness_ctrl_map(&cfg, 3100));
}

/* ── US2: smoothing ───────────────────────────────────────────────────── */

static void test_first_valid_sample_seeds_level_without_ramp(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    TEST_ASSERT_EQUAL_UINT8(128, brightness_ctrl_level(&c));   /* fallback until seeded */

    unsigned e = brightness_ctrl_update(&c, true, 50);          /* dark room at boot */
    TEST_ASSERT_TRUE(e & BRIGHTNESS_EVT_LEVEL_CHANGED);
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_level(&c));
}

static void test_steady_noisy_input_does_not_change_level(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    uint32_t seed = 12345;

    feed(&c, true, 800, 1);
    for (int i = 0; i < 200; i++) {                 /* settle */
        seed = seed * 1103515245u + 12345u;
        feed(&c, true, 800 + (int)((seed >> 16) % 21) - 10, 1);
    }
    int changes = 0;
    for (int i = 0; i < 1000; i++) {
        seed = seed * 1103515245u + 12345u;
        changes += feed(&c, true, 800 + (int)((seed >> 16) % 21) - 10, 1).changes;
    }
    TEST_ASSERT_EQUAL_INT(0, changes);
}

static void test_single_sample_spike_has_little_effect(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 800, 100);
    int base = brightness_ctrl_level(&c);

    brightness_ctrl_update(&c, true, 3100);          /* one flash of light */
    int peak = brightness_ctrl_level(&c);
    for (int i = 0; i < 100; i++) {
        brightness_ctrl_update(&c, true, 800);
        if (brightness_ctrl_level(&c) > peak) {
            peak = brightness_ctrl_level(&c);
        }
    }
    TEST_ASSERT_LESS_THAN_INT((cfg.max_level - base) / 4, peak - base);
}

static void test_sustained_step_is_followed_gradually(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 100, 50);
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_level(&c));

    int changes = 0;
    uint8_t prev = brightness_ctrl_level(&c);
    for (int i = 0; i < 200; i++) {                  /* 10 s at 50 ms */
        changes += feed(&c, true, 1500, 1).changes;
        uint8_t now = brightness_ctrl_level(&c);
        TEST_ASSERT_TRUE(now >= prev);
        TEST_ASSERT_LESS_THAN_INT(60, now - prev);   /* no single abrupt jump */
        prev = now;
    }
    TEST_ASSERT_GREATER_OR_EQUAL_INT(10, changes);   /* passed through intermediate levels */
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(cfg.max_level - 2, brightness_ctrl_level(&c));
}

static void test_input_at_thresholds_does_not_oscillate(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;

    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, cfg.dark_mv, 1);
    TEST_ASSERT_EQUAL_INT(0, feed(&c, true, cfg.dark_mv, 500).changes);
    TEST_ASSERT_EQUAL_UINT8(cfg.min_level, brightness_ctrl_level(&c));

    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, cfg.bright_mv, 1);
    TEST_ASSERT_EQUAL_INT(0, feed(&c, true, cfg.bright_mv, 500).changes);
    TEST_ASSERT_EQUAL_UINT8(cfg.max_level, brightness_ctrl_level(&c));
}

static void test_falling_light_reaches_exact_minimum(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 1500, 10);
    feed(&c, true, 0, 600);
    TEST_ASSERT_EQUAL_UINT8(cfg.min_level, brightness_ctrl_level(&c));
}

/* ── US3: configuration validity ──────────────────────────────────────── */

static void test_cfg_valid_accepts_defaults_and_rejects_bad_values(void)
{
    brightness_cfg_t cfg = default_cfg();
    TEST_ASSERT_TRUE(brightness_cfg_valid(&cfg));
    TEST_ASSERT_FALSE(brightness_cfg_valid(NULL));

    cfg = default_cfg(); cfg.min_level = 200; cfg.max_level = 100;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));                 /* min > max */
    cfg = default_cfg(); cfg.min_level = 0;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));                 /* never 0 */
    cfg = default_cfg(); cfg.fallback_level = 0;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));
    cfg = default_cfg(); cfg.dark_mv = 1500;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));                 /* dark >= bright */
    cfg = default_cfg(); cfg.bright_mv = 3101;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));                 /* above full scale */
    cfg = default_cfg(); cfg.alpha_q8 = 0;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));
    cfg = default_cfg(); cfg.alpha_q8 = 257;
    TEST_ASSERT_FALSE(brightness_cfg_valid(&cfg));

    cfg = default_cfg(); cfg.min_level = 50; cfg.max_level = 50;
    TEST_ASSERT_TRUE(brightness_cfg_valid(&cfg));                  /* fixed level is allowed */
}

/* ── US4: fault handling ──────────────────────────────────────────────── */

static void test_fault_is_entered_once_after_20_failed_reads(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 1500, 5);
    TEST_ASSERT_EQUAL_UINT8(255, brightness_ctrl_level(&c));

    TEST_ASSERT_EQUAL_UINT(0, feed(&c, false, 0, BRIGHTNESS_FAULT_AFTER - 1).events);
    TEST_ASSERT_EQUAL_UINT8(255, brightness_ctrl_level(&c));

    unsigned e = brightness_ctrl_update(&c, false, 0);
    TEST_ASSERT_TRUE(e & BRIGHTNESS_EVT_FAULT_ENTERED);
    TEST_ASSERT_TRUE(e & BRIGHTNESS_EVT_LEVEL_CHANGED);
    TEST_ASSERT_EQUAL_UINT8(128, brightness_ctrl_level(&c));

    TEST_ASSERT_EQUAL_UINT(0, feed(&c, false, 0, 100).events);     /* no repeated events */
}

static void test_fault_before_first_sample_keeps_fallback(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed_result_t r = feed(&c, false, 0, BRIGHTNESS_FAULT_AFTER);
    TEST_ASSERT_TRUE(r.events & BRIGHTNESS_EVT_FAULT_ENTERED);
    TEST_ASSERT_EQUAL_UINT8(128, brightness_ctrl_level(&c));
}

static void test_isolated_failures_do_not_cause_a_fault(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 800, 5);
    for (int i = 0; i < 100; i++) {
        feed(&c, false, 0, BRIGHTNESS_FAULT_AFTER - 1);
        feed(&c, true, 800, 1);
    }
    TEST_ASSERT_FALSE(c.fault);
}

static void test_fault_clears_after_20_good_reads_and_tracking_resumes(void)
{
    brightness_cfg_t cfg = default_cfg();
    brightness_ctrl_t c;
    brightness_ctrl_init(&c, &cfg);
    feed(&c, true, 1500, 5);
    feed(&c, false, 0, BRIGHTNESS_FAULT_AFTER);
    TEST_ASSERT_EQUAL_UINT8(128, brightness_ctrl_level(&c));

    /* an isolated good read does not clear the fault, and a failure restarts the count */
    TEST_ASSERT_EQUAL_UINT(0, feed(&c, true, 100, BRIGHTNESS_RECOVER_AFTER - 1).events);
    feed(&c, false, 0, 1);
    TEST_ASSERT_EQUAL_UINT(0, feed(&c, true, 100, BRIGHTNESS_RECOVER_AFTER - 1).events);
    TEST_ASSERT_EQUAL_UINT8(128, brightness_ctrl_level(&c));

    unsigned e = brightness_ctrl_update(&c, true, 100);
    TEST_ASSERT_TRUE(e & BRIGHTNESS_EVT_FAULT_CLEARED);
    TEST_ASSERT_TRUE(e & BRIGHTNESS_EVT_LEVEL_CHANGED);
    TEST_ASSERT_EQUAL_UINT8(8, brightness_ctrl_level(&c));          /* re-seeded, no ramp */

    feed(&c, true, 1500, 400);                                      /* tracking resumed */
    TEST_ASSERT_GREATER_OR_EQUAL_UINT8(cfg.max_level - 2, brightness_ctrl_level(&c));
}

void run_brightness_ctrl_tests(void)
{
    RUN_TEST(test_map_is_min_at_or_below_dark_and_max_at_or_above_bright);
    RUN_TEST(test_map_is_bounded_and_monotonic);
    RUN_TEST(test_map_midpoint_is_below_linear_midpoint);
    RUN_TEST(test_map_handles_equal_min_and_max);
    RUN_TEST(test_first_valid_sample_seeds_level_without_ramp);
    RUN_TEST(test_steady_noisy_input_does_not_change_level);
    RUN_TEST(test_single_sample_spike_has_little_effect);
    RUN_TEST(test_sustained_step_is_followed_gradually);
    RUN_TEST(test_input_at_thresholds_does_not_oscillate);
    RUN_TEST(test_falling_light_reaches_exact_minimum);
    RUN_TEST(test_cfg_valid_accepts_defaults_and_rejects_bad_values);
    RUN_TEST(test_fault_is_entered_once_after_20_failed_reads);
    RUN_TEST(test_fault_before_first_sample_keeps_fallback);
    RUN_TEST(test_isolated_failures_do_not_cause_a_fault);
    RUN_TEST(test_fault_clears_after_20_good_reads_and_tracking_resumes);
}
