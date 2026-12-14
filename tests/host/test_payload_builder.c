#include "unity.h"
#include <string.h>
#include "payload_builder.h"

static app_state_t make_state(wifi_state_t wifi, time_sync_state_t time_s, weather_freshness_t fresh)
{
    app_state_t s;
    memset(&s, 0, sizeof(s));
    s.wifi_state        = wifi;
    s.time_state        = time_s;
    s.weather.freshness = fresh;
    s.local_time.tm_year = 126;   /* 2026 */
    s.local_time.tm_mon  = 10;
    s.local_time.tm_mday = 20;
    s.local_time.tm_wday = 5;
    s.local_time.tm_hour = 20;
    s.local_time.tm_min  = 55;
    s.local_time.tm_sec  = 43;
    return s;
}

static void test_payload_time_synced(void)
{
    app_state_t s = make_state(WIFI_STATE_CONNECTED, TIME_STATE_SYNCED, WEATHER_FRESH);
    display_payload_t p;
    build_display_payload(&s, &p);
    TEST_ASSERT_TRUE(p.time_valid);
    TEST_ASSERT_EQUAL_INT(126, p.local_time.tm_year);
    TEST_ASSERT_EQUAL_INT(20, p.local_time.tm_mday);
    TEST_ASSERT_EQUAL_INT(20, p.local_time.tm_hour);
    TEST_ASSERT_EQUAL_INT(43, p.local_time.tm_sec);
}

static void test_payload_time_not_synced(void)
{
    app_state_t s = make_state(WIFI_STATE_CONNECTING, TIME_STATE_NOT_SYNCED, WEATHER_UNAVAILABLE);
    display_payload_t p;
    build_display_payload(&s, &p);
    TEST_ASSERT_FALSE(p.time_valid);
}

static void test_payload_weather_states(void)
{
    display_payload_t p;
    app_state_t s = make_state(WIFI_STATE_CONNECTED, TIME_STATE_SYNCED, WEATHER_FRESH);
    s.weather.current_temp = 10.4f;
    strcpy(s.weather.current_icon_code, "02d");

    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_WEATHER_FRESH, p.weather_state);
    TEST_ASSERT_EQUAL_FLOAT(10.4f, p.temperature);
    TEST_ASSERT_EQUAL_STRING("02d", p.icon_code);

    s.weather.freshness = WEATHER_STALE;
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_WEATHER_STALE, p.weather_state);
    TEST_ASSERT_EQUAL_STRING("02d", p.icon_code);   /* last known icon is kept */

    s.weather.freshness = WEATHER_UNAVAILABLE;
    s.weather.current_icon_code[0] = '\0';
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_WEATHER_UNAVAILABLE, p.weather_state);
    TEST_ASSERT_EQUAL_STRING("", p.icon_code);
}

static void test_payload_status_indicator(void)
{
    display_payload_t p;
    app_state_t s = make_state(WIFI_STATE_CONNECTED, TIME_STATE_NOT_SYNCED, WEATHER_UNAVAILABLE);
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_STATUS_GRAY, p.status_level);
    TEST_ASSERT_EQUAL_STRING("no sync", p.status_label);

    s = make_state(WIFI_STATE_CONNECTED, TIME_STATE_SYNCED, WEATHER_FRESH);
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_STATUS_GREEN, p.status_level);
    TEST_ASSERT_EQUAL_STRING("synced", p.status_label);

    s = make_state(WIFI_STATE_OFFLINE, TIME_STATE_SYNCED, WEATHER_STALE);
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_INT(DISPLAY_STATUS_YELLOW, p.status_level);
    TEST_ASSERT_EQUAL_STRING("no wifi", p.status_label);
}

static void test_payload_legacy_oled_fields_unchanged(void)
{
    display_payload_t p;
    app_state_t s = make_state(WIFI_STATE_CONNECTED, TIME_STATE_SYNCED, WEATHER_STALE);
    s.weather.current_temp = 21.0f;
    strcpy(s.weather.current_condition_text, "few clouds");
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_STRING("20:55:43", p.time_str);
    TEST_ASSERT_EQUAL_STRING("21\xC2\xB0  few clouds", p.weather_summary);
    TEST_ASSERT_TRUE(p.weather_stale);
    TEST_ASSERT_EQUAL_STRING("Weather stale", p.status);

    s.weather.freshness = WEATHER_UNAVAILABLE;
    build_display_payload(&s, &p);
    TEST_ASSERT_EQUAL_STRING("Weather N/A", p.weather_summary);
    TEST_ASSERT_FALSE(p.weather_stale);
}

void run_payload_builder_tests(void)
{
    RUN_TEST(test_payload_time_synced);
    RUN_TEST(test_payload_time_not_synced);
    RUN_TEST(test_payload_weather_states);
    RUN_TEST(test_payload_status_indicator);
    RUN_TEST(test_payload_legacy_oled_fields_unchanged);
}
