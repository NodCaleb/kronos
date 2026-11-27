#include "unity.h"
#include <math.h>
#include <string.h>
#include "display_format.h"

static struct tm make_tm(int year, int mon, int mday, int wday, int hour, int min, int sec)
{
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = year - 1900;
    t.tm_mon  = mon - 1;
    t.tm_mday = mday;
    t.tm_wday = wday;
    t.tm_hour = hour;
    t.tm_min  = min;
    t.tm_sec  = sec;
    return t;
}

/* ── date / weekday / time ──────────────────────────────────────────────── */

static void test_format_date_normal(void)
{
    struct tm t = make_tm(2026, 11, 22, 0, 22, 24, 18);
    char buf[16];
    display_format_date(&t, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("22.11.2026", buf);
    t = make_tm(2027, 1, 5, 2, 0, 0, 0);
    display_format_date(&t, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("05.01.2027", buf);
}

static void test_format_time_normal_and_midnight(void)
{
    struct tm t = make_tm(2026, 11, 22, 0, 22, 24, 18);
    char hm[8], sec[8];
    display_format_time_hm(&t, true, hm, sizeof(hm));
    display_format_time_sec(&t, true, sec, sizeof(sec));
    TEST_ASSERT_EQUAL_STRING("22:24", hm);
    TEST_ASSERT_EQUAL_STRING(":18", sec);

    t = make_tm(2026, 11, 23, 1, 0, 0, 0);
    display_format_time_hm(&t, true, hm, sizeof(hm));
    display_format_time_sec(&t, true, sec, sizeof(sec));
    TEST_ASSERT_EQUAL_STRING("00:00", hm);
    TEST_ASSERT_EQUAL_STRING(":00", sec);

    t = make_tm(2026, 11, 23, 1, 23, 59, 59);
    display_format_time_hm(&t, true, hm, sizeof(hm));
    display_format_time_sec(&t, true, sec, sizeof(sec));
    TEST_ASSERT_EQUAL_STRING("23:59", hm);
    TEST_ASSERT_EQUAL_STRING(":59", sec);
}

static void test_format_weekday_all_seven(void)
{
    static const char *const expected[7] = {
        "\xD0\x92\xD0\xA1",  /* ВС */
        "\xD0\x9F\xD0\x9D",  /* ПН */
        "\xD0\x92\xD0\xA2",  /* ВТ */
        "\xD0\xA1\xD0\xA0",  /* СР */
        "\xD0\xA7\xD0\xA2",  /* ЧТ */
        "\xD0\x9F\xD0\xA2",  /* ПТ */
        "\xD0\xA1\xD0\x91",  /* СБ */
    };
    char buf[8];
    for (int wday = 0; wday < 7; wday++) {
        struct tm t = make_tm(2026, 11, 22, wday, 12, 0, 0);
        display_format_weekday(&t, true, buf, sizeof(buf));
        TEST_ASSERT_EQUAL_STRING(expected[wday], buf);
    }
}

static void test_format_invalid_tm_gives_placeholders(void)
{
    char buf[16];
    struct tm bad = make_tm(2026, 11, 22, 9, 25, 61, 75);   /* wday, hour, min, sec out of range */
    display_format_weekday(&bad, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--", buf);
    display_format_time_hm(&bad, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--:--", buf);
    display_format_time_sec(&bad, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(":--", buf);

    struct tm bad_date = make_tm(2026, 13, 40, 0, 0, 0, 0);
    display_format_date(&bad_date, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--.--.----", buf);

    struct tm t = make_tm(2026, 11, 22, 0, 22, 24, 18);
    t.tm_mday = 0;
    display_format_date(&t, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--.--.----", buf);
}

static void test_format_not_valid_gives_placeholders(void)
{
    struct tm t = make_tm(2026, 11, 22, 0, 22, 24, 18);
    char buf[16];
    display_format_date(&t, false, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--.--.----", buf);
    display_format_weekday(&t, false, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--", buf);
    display_format_time_hm(&t, false, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--:--", buf);
    display_format_time_sec(&t, false, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(":--", buf);
    display_format_date(NULL, true, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("--.--.----", buf);
}

static void test_format_tiny_buffers_stay_terminated(void)
{
    struct tm t = make_tm(2026, 11, 22, 5, 22, 24, 18);
    for (size_t len = 1; len <= 3; len++) {
        char buf[8];
        memset(buf, 'X', sizeof(buf));
        display_format_date(&t, true, buf, len);
        TEST_ASSERT_EQUAL_INT(0, buf[len - 1] == '\0' ? 0 : 1);
        TEST_ASSERT_EQUAL_CHAR('X', buf[len]);   /* nothing written past len */

        memset(buf, 'X', sizeof(buf));
        display_format_weekday(&t, true, buf, len);
        TEST_ASSERT_EQUAL_CHAR('\0', buf[len - 1]);
        TEST_ASSERT_EQUAL_CHAR('X', buf[len]);

        memset(buf, 'X', sizeof(buf));
        display_format_time_hm(&t, false, buf, len);
        TEST_ASSERT_EQUAL_CHAR('\0', buf[len - 1]);
        TEST_ASSERT_EQUAL_CHAR('X', buf[len]);

        memset(buf, 'X', sizeof(buf));
        display_format_temperature(21.0f, true, buf, len);
        TEST_ASSERT_EQUAL_CHAR('\0', buf[len - 1]);
        TEST_ASSERT_EQUAL_CHAR('X', buf[len]);
    }
    char untouched[2] = { 'X', 'X' };
    display_format_date(&t, true, untouched, 0);
    TEST_ASSERT_EQUAL_CHAR('X', untouched[0]);
    display_format_date(&t, true, NULL, 8);   /* must not crash */
}

/* ── temperature ────────────────────────────────────────────────────────── */

static void expect_temp(float t, bool valid, const char *expected)
{
    char buf[12];
    display_format_temperature(t, valid, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(expected, buf);
}

static void test_format_temperature_signs(void)
{
    expect_temp(25.0f, true, "+25\xC2\xB0");
    expect_temp(5.0f, true, "+5\xC2\xB0");
    expect_temp(-7.0f, true, "-7\xC2\xB0");
    expect_temp(0.0f, true, "0\xC2\xB0");
    expect_temp(99.0f, true, "+99\xC2\xB0");
    expect_temp(-99.0f, true, "-99\xC2\xB0");
}

static void test_format_temperature_rounding(void)
{
    expect_temp(-0.4f, true, "0\xC2\xB0");
    expect_temp(0.4f, true, "0\xC2\xB0");
    expect_temp(0.5f, true, "+1\xC2\xB0");
    expect_temp(-0.5f, true, "-1\xC2\xB0");
    expect_temp(24.6f, true, "+25\xC2\xB0");
    expect_temp(-6.6f, true, "-7\xC2\xB0");
}

static void test_format_temperature_out_of_range_and_invalid(void)
{
    expect_temp(99.5f, true, "--\xC2\xB0");
    expect_temp(120.0f, true, "--\xC2\xB0");
    expect_temp(-100.0f, true, "--\xC2\xB0");
    expect_temp(NAN, true, "--\xC2\xB0");
    expect_temp(INFINITY, true, "--\xC2\xB0");
    expect_temp(21.0f, false, "--\xC2\xB0");
}

/* ── icon index ─────────────────────────────────────────────────────────── */

static void test_icon_index_all_valid_codes(void)
{
    static const char *const codes[18] = {
        "01d", "01n", "02d", "02n", "03d", "03n", "04d", "04n", "09d",
        "09n", "10d", "10n", "11d", "11n", "13d", "13n", "50d", "50n",
    };
    for (int i = 0; i < 18; i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(i, display_icon_index(codes[i]), codes[i]);
    }
}

static void test_icon_index_rejects_invalid(void)
{
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index(NULL));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index(""));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("0"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("01"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("01x"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("99d"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("05d"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("01dd"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("../x"));
    TEST_ASSERT_EQUAL_INT(-1, display_icon_index("01D"));
}

void run_display_format_tests(void)
{
    RUN_TEST(test_format_date_normal);
    RUN_TEST(test_format_time_normal_and_midnight);
    RUN_TEST(test_format_weekday_all_seven);
    RUN_TEST(test_format_invalid_tm_gives_placeholders);
    RUN_TEST(test_format_not_valid_gives_placeholders);
    RUN_TEST(test_format_tiny_buffers_stay_terminated);
    RUN_TEST(test_format_temperature_signs);
    RUN_TEST(test_format_temperature_rounding);
    RUN_TEST(test_format_temperature_out_of_range_and_invalid);
    RUN_TEST(test_icon_index_all_valid_codes);
    RUN_TEST(test_icon_index_rejects_invalid);
}
