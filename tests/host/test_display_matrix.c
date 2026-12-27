#include "unity.h"
#include <string.h>
#include "host_stubs.h"
#include "display.h"
#include "layout.h"
#include "panel.h"

/* ── stub panel: records what the display module sends to the hardware ──── */

static esp_err_t s_panel_result;
static int       s_blit_count;
static rect_t    s_blits[32];

esp_err_t panel_init(void)
{
    return s_panel_result;
}

void panel_blit_rgb888(int x, int y, int w, int h, const uint8_t *rgb, int stride_bytes)
{
    (void)rgb;
    (void)stride_bytes;
    if (s_blit_count < (int)(sizeof(s_blits) / sizeof(s_blits[0]))) {
        s_blits[s_blit_count] = (rect_t){ x, y, w, h };
    }
    s_blit_count++;
}

void panel_clear(void) {}

static int     s_brightness_calls;
static uint8_t s_last_brightness;

void panel_set_brightness(uint8_t level)
{
    s_brightness_calls++;
    s_last_brightness = level;
}

static display_payload_t sample_payload(void)
{
    display_payload_t p;
    memset(&p, 0, sizeof(p));
    p.time_valid = true;
    p.local_time.tm_year = 126;
    p.local_time.tm_mon  = 10;
    p.local_time.tm_mday = 20;
    p.local_time.tm_wday = 5;
    p.local_time.tm_hour = 20;
    p.local_time.tm_min  = 55;
    p.local_time.tm_sec  = 43;
    p.temperature   = 10.0f;
    p.weather_state = DISPLAY_WEATHER_FRESH;
    strcpy(p.icon_code, "02d");
    p.status_level = DISPLAY_STATUS_GREEN;
    strcpy(p.status_label, "synced");
    return p;
}

static void start_display(void)
{
    s_panel_result = ESP_OK;
    s_blit_count = 0;
    TEST_ASSERT_EQUAL_INT(ESP_OK, display_init());
}

/* SC-008: a missing panel never aborts and never crashes later calls */
static void test_init_failure_is_non_fatal_and_calls_are_noops(void)
{
    display_payload_t p = sample_payload();
    s_panel_result = ESP_FAIL;
    s_blit_count = 0;

    TEST_ASSERT_NOT_EQUAL(ESP_OK, display_init());
    display_render(&p);
    display_render(NULL);
    display_show_message("line one", "line two");
    display_render(&p);
    TEST_ASSERT_EQUAL_INT(0, s_blit_count);
}

static void test_first_render_blits_full_screen_after_boot_message(void)
{
    display_payload_t p = sample_payload();
    start_display();
    TEST_ASSERT_EQUAL_INT(1, s_blit_count);       /* boot message */
    s_blit_count = 0;

    display_render(&p);
    TEST_ASSERT_EQUAL_INT(1, s_blit_count);
    TEST_ASSERT_EQUAL_INT(0, s_blits[0].x);
    TEST_ASSERT_EQUAL_INT(0, s_blits[0].y);
    TEST_ASSERT_EQUAL_INT(64, s_blits[0].w);
    TEST_ASSERT_EQUAL_INT(64, s_blits[0].h);
}

/* FR-016: identical payloads send nothing; one changed field sends only its rectangle */
static void test_only_changed_fields_are_blitted(void)
{
    display_payload_t p = sample_payload();
    rect_t seconds = LAYOUT_SECONDS_RECT;
    start_display();
    display_render(&p);

    s_blit_count = 0;
    display_render(&p);
    TEST_ASSERT_EQUAL_INT(0, s_blit_count);

    p.local_time.tm_sec = 44;
    display_render(&p);
    TEST_ASSERT_EQUAL_INT(1, s_blit_count);
    TEST_ASSERT_EQUAL_INT(seconds.x, s_blits[0].x);
    TEST_ASSERT_EQUAL_INT(seconds.y, s_blits[0].y);
    TEST_ASSERT_EQUAL_INT(seconds.w, s_blits[0].w);
    TEST_ASSERT_EQUAL_INT(seconds.h, s_blits[0].h);
}

static void test_message_forces_full_redraw_on_next_render(void)
{
    display_payload_t p = sample_payload();
    start_display();
    display_render(&p);

    s_blit_count = 0;
    display_show_message("Connecting Wi-Fi...", NULL);
    TEST_ASSERT_EQUAL_INT(1, s_blit_count);

    s_blit_count = 0;
    display_render(&p);                            /* same payload as before the message */
    TEST_ASSERT_EQUAL_INT(1, s_blit_count);
    TEST_ASSERT_EQUAL_INT(64, s_blits[0].w);
    TEST_ASSERT_EQUAL_INT(64, s_blits[0].h);
}

static void test_message_handles_null_and_long_lines(void)
{
    start_display();
    display_show_message(NULL, NULL);
    display_show_message("a very long message that has to wrap over several rows", "second");
    TEST_ASSERT_GREATER_THAN_INT(0, s_blit_count);
}

static void test_set_brightness_forwards_after_init_and_is_noop_without_panel(void)
{
    s_brightness_calls = 0;
    s_panel_result = ESP_FAIL;
    TEST_ASSERT_NOT_EQUAL(ESP_OK, display_init());
    display_set_brightness(100);
    TEST_ASSERT_EQUAL_INT(0, s_brightness_calls);

    start_display();
    display_set_brightness(42);
    TEST_ASSERT_EQUAL_INT(1, s_brightness_calls);
    TEST_ASSERT_EQUAL_UINT8(42, s_last_brightness);
}

void run_display_matrix_tests(void)
{
    RUN_TEST(test_init_failure_is_non_fatal_and_calls_are_noops);
    RUN_TEST(test_first_render_blits_full_screen_after_boot_message);
    RUN_TEST(test_only_changed_fields_are_blitted);
    RUN_TEST(test_message_forces_full_redraw_on_next_render);
    RUN_TEST(test_message_handles_null_and_long_lines);
    RUN_TEST(test_set_brightness_forwards_after_init_and_is_noop_without_panel);
}
