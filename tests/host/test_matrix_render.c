#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "canvas.h"
#include "font.h"
#include "assets.h"
#include "layout.h"
#include "display_format.h"

/* Canvas embedded between canary bytes to detect out-of-bounds writes */
typedef struct {
    uint8_t  pre[512];
    canvas_t canvas;
    uint8_t  post[512];
} guarded_canvas_t;

static void guarded_init(guarded_canvas_t *g)
{
    memset(g->pre, 0xAA, sizeof(g->pre));
    memset(&g->canvas, 0, sizeof(g->canvas));
    memset(g->post, 0xAA, sizeof(g->post));
}

static void guarded_check(const guarded_canvas_t *g)
{
    for (size_t i = 0; i < sizeof(g->pre); i++) {
        TEST_ASSERT_EQUAL_HEX8(0xAA, g->pre[i]);
        TEST_ASSERT_EQUAL_HEX8(0xAA, g->post[i]);
    }
}

static uint32_t pixel(const canvas_t *c, int x, int y)
{
    const uint8_t *p = &c->px[((size_t)y * CANVAS_WIDTH + (size_t)x) * 3];
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
}

static int count_lit(const canvas_t *c)
{
    int n = 0;
    for (int y = 0; y < CANVAS_HEIGHT; y++) {
        for (int x = 0; x < CANVAS_WIDTH; x++) {
            if (pixel(c, x, y) != 0) {
                n++;
            }
        }
    }
    return n;
}

/* ── canvas ─────────────────────────────────────────────────────────────── */

static void test_canvas_fill_inside(void)
{
    guarded_canvas_t g;
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, 10, 20, 3, 2, 0x123456);
    TEST_ASSERT_EQUAL_HEX32(0x123456, pixel(&g.canvas, 10, 20));
    TEST_ASSERT_EQUAL_HEX32(0x123456, pixel(&g.canvas, 12, 21));
    TEST_ASSERT_EQUAL_HEX32(0, pixel(&g.canvas, 13, 21));
    TEST_ASSERT_EQUAL_INT(6, count_lit(&g.canvas));
    guarded_check(&g);
}

static void test_canvas_fill_clips_at_all_edges(void)
{
    guarded_canvas_t g;
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, -5, -5, 10, 10, 0xFFFFFF);          /* top-left */
    TEST_ASSERT_EQUAL_INT(25, count_lit(&g.canvas));
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, CANVAS_WIDTH - 3, -2, 10, 5, 0xFFFFFF);   /* top-right */
    TEST_ASSERT_EQUAL_INT(9, count_lit(&g.canvas));
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, -2, CANVAS_HEIGHT - 4, 5, 10, 0xFFFFFF);  /* bottom-left */
    TEST_ASSERT_EQUAL_INT(12, count_lit(&g.canvas));
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, CANVAS_WIDTH - 1, CANVAS_HEIGHT - 1, 50, 50, 0xFFFFFF); /* bottom-right */
    TEST_ASSERT_EQUAL_INT(1, count_lit(&g.canvas));
    guarded_init(&g);
    canvas_fill_rect(&g.canvas, 100, 100, 5, 5, 0xFFFFFF);          /* fully outside */
    canvas_fill_rect(&g.canvas, 5, 5, 0, 5, 0xFFFFFF);              /* empty */
    canvas_fill_rect(&g.canvas, 5, 5, -3, 5, 0xFFFFFF);
    TEST_ASSERT_EQUAL_INT(0, count_lit(&g.canvas));
    guarded_check(&g);
}

static void test_canvas_draw_rgb888_clips(void)
{
    guarded_canvas_t g;
    uint8_t img[4 * 4 * 3];
    memset(img, 0xFF, sizeof(img));
    guarded_init(&g);
    canvas_draw_rgb888(&g.canvas, -2, -2, 4, 4, img);
    TEST_ASSERT_EQUAL_INT(4, count_lit(&g.canvas));
    guarded_init(&g);
    canvas_draw_rgb888(&g.canvas, CANVAS_WIDTH - 2, CANVAS_HEIGHT - 2, 4, 4, img);
    TEST_ASSERT_EQUAL_INT(4, count_lit(&g.canvas));
    canvas_draw_rgb888(&g.canvas, 0, 0, 4, 4, NULL);
    guarded_check(&g);
}

static void test_canvas_draw_rgb888_channel_order(void)
{
    canvas_t c;
    const uint8_t img[3] = { 0x11, 0x22, 0x33 };
    memset(&c, 0, sizeof(c));
    canvas_draw_rgb888(&c, 7, 9, 1, 1, img);
    TEST_ASSERT_EQUAL_HEX32(0x112233, pixel(&c, 7, 9));
}

/* ── font ───────────────────────────────────────────────────────────────── */

static int lit_pixels_of(const matrix_font_t *f, const char *text)
{
    canvas_t c;
    memset(&c, 0, sizeof(c));
    font_draw_utf8(&c, f, 0, 0, text, 0xFFFFFF);
    return count_lit(&c);
}

static void test_font_digits_and_symbols_have_pixels(void)
{
    const char digits[] = "0123456789";
    for (const char *d = digits; *d; d++) {
        char s[2] = { *d, 0 };
        TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_10x20, s));
        TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_9x18b, s));
        TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_6x12, s));
        TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_6x9, s));
    }
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_10x20, "+"));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_10x20, "-"));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_10x20, "\xC2\xB0"));   /* ° */
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_9x18b, ":"));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_6x12, "."));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_6x9, ":"));
}

static void test_font_cyrillic_weekdays(void)
{
    const char *days[] = {
        "\xD0\x9F\xD0\x9D",  /* ПН */
        "\xD0\x92\xD0\xA2",  /* ВТ */
        "\xD0\xA1\xD0\xA0",  /* СР */
        "\xD0\xA7\xD0\xA2",  /* ЧТ */
        "\xD0\x9F\xD0\xA2",  /* ПТ */
        "\xD0\xA1\xD0\x91",  /* СБ */
        "\xD0\x92\xD0\xA1",  /* ВС */
    };
    for (size_t i = 0; i < sizeof(days) / sizeof(days[0]); i++) {
        TEST_ASSERT_EQUAL_INT(12, font_measure_utf8(&font_6x9, days[i]));
        TEST_ASSERT_GREATER_THAN_INT(0, lit_pixels_of(&font_6x9, days[i]));
    }
}

static void test_font_unknown_glyph_is_skipped(void)
{
    /* 'Z' is not in the 6x9 subset: only the two digits advance the cursor */
    TEST_ASSERT_EQUAL_INT(12, font_measure_utf8(&font_6x9, "1Z2"));
    TEST_ASSERT_EQUAL_INT(lit_pixels_of(&font_6x9, "12"), lit_pixels_of(&font_6x9, "1Z2"));
}

static void test_font_never_reads_past_nul(void)
{
    char truncated2[2] = { (char)0xD0, 0 };               /* 2-byte sequence cut off */
    char truncated3[3] = { (char)0xE2, (char)0x82, 0 };   /* 3-byte sequence cut off */
    TEST_ASSERT_EQUAL_INT(0, font_measure_utf8(&font_6x9, truncated2));
    TEST_ASSERT_EQUAL_INT(0, font_measure_utf8(&font_6x9, truncated3));
    TEST_ASSERT_EQUAL_INT(0, lit_pixels_of(&font_6x9, truncated2));
    TEST_ASSERT_EQUAL_INT(0, font_measure_utf8(&font_6x9, ""));
    TEST_ASSERT_EQUAL_INT(0, font_measure_utf8(&font_6x9, NULL));
}

static void test_font_draw_clips_to_canvas(void)
{
    guarded_canvas_t g;
    guarded_init(&g);
    font_draw_utf8(&g.canvas, &font_10x20, -5, -5, "+25\xC2\xB0", 0xFFFFFF);
    font_draw_utf8(&g.canvas, &font_10x20, CANVAS_WIDTH - 5, CANVAS_HEIGHT - 5, "88", 0xFFFFFF);
    guarded_check(&g);
}

static void test_font_clip_rect_limits_pixels(void)
{
    canvas_t c;
    rect_t clip = { 0, 0, 5, 40 };
    memset(&c, 0, sizeof(c));
    font_draw_utf8_clip(&c, &font_10x20, 0, 0, "88", 0xFFFFFF, &clip);
    for (int y = 0; y < CANVAS_HEIGHT; y++) {
        for (int x = clip.w; x < CANVAS_WIDTH; x++) {
            TEST_ASSERT_EQUAL_HEX32(0, pixel(&c, x, y));
        }
    }
    TEST_ASSERT_GREATER_THAN_INT(0, count_lit(&c));
}

static void test_font_4x6_covers_printable_ascii(void)
{
    char all[96];
    int n = 0;
    for (int ch = 0x20; ch <= 0x7E; ch++) {
        all[n++] = (char)ch;
    }
    all[n] = '\0';
    TEST_ASSERT_EQUAL_INT(95 * 4, font_measure_utf8(&font_4x6, all));
}

static void test_font_draw_returns_advance(void)
{
    canvas_t c;
    memset(&c, 0, sizeof(c));
    TEST_ASSERT_EQUAL_INT(40, font_draw_utf8(&c, &font_10x20, 0, 0, "+25\xC2\xB0", 0xFFFFFF));
}

/* ── assets ─────────────────────────────────────────────────────────────── */

static int read_bmp24_rgb(const char *path, int size, uint8_t *out)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    uint8_t hdr[54];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) {
        fclose(f);
        return -2;
    }
    uint32_t off = (uint32_t)hdr[10] | ((uint32_t)hdr[11] << 8) | ((uint32_t)hdr[12] << 16);
    int stride = ((size * 3 + 3) / 4) * 4;
    uint8_t row[64 * 3 + 4];
    for (int y = 0; y < size; y++) {
        /* bottom-up storage: file row 0 is the bottom image row */
        fseek(f, (long)(off + (uint32_t)(size - 1 - y) * (uint32_t)stride), SEEK_SET);
        if (fread(row, 1, (size_t)size * 3, f) != (size_t)size * 3) {
            fclose(f);
            return -3;
        }
        for (int x = 0; x < size; x++) {
            out[(y * size + x) * 3 + 0] = row[x * 3 + 2];
            out[(y * size + x) * 3 + 1] = row[x * 3 + 1];
            out[(y * size + x) * 3 + 2] = row[x * 3 + 0];
        }
    }
    fclose(f);
    return 0;
}

static void test_assets_weather_icons_complete(void)
{
    TEST_ASSERT_EQUAL_INT(18, WEATHER_ICON_COUNT);
    TEST_ASSERT_EQUAL_size_t(1728, sizeof(weather_icons[0].rgb));
    for (int i = 0; i < WEATHER_ICON_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT(3, (int)strlen(weather_icons[i].code));
        for (int j = i + 1; j < WEATHER_ICON_COUNT; j++) {
            TEST_ASSERT_NOT_EQUAL(0, strcmp(weather_icons[i].code, weather_icons[j].code));
        }
    }
    TEST_ASSERT_EQUAL_STRING("01d", weather_icons[0].code);
    TEST_ASSERT_EQUAL_STRING("50n", weather_icons[WEATHER_ICON_COUNT - 1].code);
}

static void test_assets_weather_icons_match_bmp_files(void)
{
    static uint8_t expected[24 * 24 * 3];
    char path[512];
    for (int i = 0; i < WEATHER_ICON_COUNT; i++) {
        snprintf(path, sizeof(path), "%s/python_screen_sample/images/%s.bmp",
                 KRONOS_REPO_DIR, weather_icons[i].code);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_bmp24_rgb(path, 24, expected), path);
        TEST_ASSERT_EQUAL_MEMORY_MESSAGE(expected, weather_icons[i].rgb, sizeof(expected), path);
    }
}

static void test_assets_status_icons_match_bmp_files(void)
{
    static const char *names[STATUS_ICON_COUNT] = { "gray", "yellow", "green" };
    uint8_t expected[4 * 4 * 3];
    char path[512];
    TEST_ASSERT_EQUAL_INT(3, STATUS_ICON_COUNT);
    for (int i = 0; i < STATUS_ICON_COUNT; i++) {
        snprintf(path, sizeof(path), "%s/python_screen_sample/images/status_%s.bmp",
                 KRONOS_REPO_DIR, names[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, read_bmp24_rgb(path, 4, expected), path);
        TEST_ASSERT_EQUAL_MEMORY_MESSAGE(expected, status_icons[i].rgb, sizeof(expected), path);
    }
}

/* ── layout ─────────────────────────────────────────────────────────────── */

typedef struct {
    int x0, y0, x1, y1;   /* inclusive; x0 > x1 when nothing is lit */
} bbox_t;

static display_payload_t sample_payload(void)
{
    display_payload_t p;
    memset(&p, 0, sizeof(p));
    p.time_valid = true;
    p.local_time.tm_year = 126;   /* 20.11.2026, Friday, 20:55:43 */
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

static bbox_t lit_bbox(const canvas_t *c, rect_t r)
{
    bbox_t b = { 1000, 1000, -1, -1 };
    for (int y = r.y; y < r.y + r.h; y++) {
        for (int x = r.x; x < r.x + r.w; x++) {
            if (pixel(c, x, y) != 0) {
                if (x < b.x0) b.x0 = x;
                if (y < b.y0) b.y0 = y;
                if (x > b.x1) b.x1 = x;
                if (y > b.y1) b.y1 = y;
            }
        }
    }
    return b;
}

static int lit_in_rect(const canvas_t *c, rect_t r)
{
    int n = 0;
    for (int y = r.y; y < r.y + r.h; y++) {
        for (int x = r.x; x < r.x + r.w; x++) {
            n += (pixel(c, x, y) != 0);
        }
    }
    return n;
}

/* True when every lit pixel inside r has exactly this colour */
static bool lit_all_color(const canvas_t *c, rect_t r, uint32_t color)
{
    for (int y = r.y; y < r.y + r.h; y++) {
        for (int x = r.x; x < r.x + r.w; x++) {
            uint32_t v = pixel(c, x, y);
            if (v != 0 && v != color) {
                return false;
            }
        }
    }
    return true;
}

static void render(layout_state_t *s, canvas_t *c, const display_payload_t *p, int *dirty_count)
{
    rect_t dirty[LAYOUT_MAX_DIRTY];
    int n = layout_render(s, c, p, dirty);
    if (dirty_count) {
        *dirty_count = n;
    }
}

static void test_layout_static_lines(void)
{
    layout_state_t s;
    canvas_t c;
    layout_init(&s, &c);
    for (int x = 0; x < CANVAS_WIDTH; x++) {
        bool in1 = (x >= 2 && x < 2 + 43);
        bool in2 = (x >= 2 && x < 2 + 60);
        TEST_ASSERT_EQUAL_HEX32(in1 ? 0x639BFF : 0, pixel(&c, x, 12));
        TEST_ASSERT_EQUAL_HEX32(in2 ? 0x639BFF : 0, pixel(&c, x, 27));
        TEST_ASSERT_EQUAL_HEX32(in2 ? 0x696A6A : 0, pixel(&c, x, 55));
    }
    TEST_ASSERT_EQUAL_INT(43 + 60 + 60, count_lit(&c));
}

static void test_layout_fields_at_reference_positions(void)
{
    layout_state_t s;
    canvas_t c;
    display_payload_t p = sample_payload();
    rect_t date = LAYOUT_DATE_RECT, weekday = LAYOUT_WEEKDAY_RECT, time_hm = LAYOUT_TIME_RECT,
           seconds = LAYOUT_SECONDS_RECT;

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);

    bbox_t b = lit_bbox(&c, date);            /* 6x12 digits drawn from (2,4) */
    TEST_ASSERT_EQUAL_INT(2, b.x0);
    TEST_ASSERT_TRUE(b.x1 <= 61 && b.y0 >= 2 && b.y1 <= 8);
    TEST_ASSERT_TRUE(lit_all_color(&c, date, 0xFFFFFF));

    b = lit_bbox(&c, weekday);                /* 6x9 Cyrillic from (51,14) */
    TEST_ASSERT_TRUE(b.x0 >= 51 && b.x1 <= 62 && b.y0 >= 11 && b.y1 <= 16);
    TEST_ASSERT_TRUE(lit_all_color(&c, weekday, 0x00FFFF));

    b = lit_bbox(&c, time_hm);                /* 9x18 bold from (1,18) */
    TEST_ASSERT_TRUE(b.x0 >= 2 && b.x1 <= 44 && b.y0 >= 15 && b.y1 <= 24);
    TEST_ASSERT_TRUE(lit_all_color(&c, time_hm, 0xFFFFFF));

    b = lit_bbox(&c, seconds);                /* 6x9 from (45,22) */
    TEST_ASSERT_TRUE(b.x0 >= 47 && b.x1 <= 61 && b.y0 >= 19 && b.y1 <= 24);
    TEST_ASSERT_TRUE(lit_all_color(&c, seconds, 0x999999));
}

static void test_layout_nothing_drawn_outside_field_rects(void)
{
    layout_state_t s;
    guarded_canvas_t g;
    canvas_t reference;
    display_payload_t p = sample_payload();
    rect_t rects[] = { LAYOUT_DATE_RECT, LAYOUT_WEEKDAY_RECT, LAYOUT_TIME_RECT, LAYOUT_SECONDS_RECT,
                       LAYOUT_TEMP_RECT, LAYOUT_WEATHER_ICON_RECT, LAYOUT_STATUS_ICON_RECT,
                       LAYOUT_STATUS_LABEL_RECT };
    guarded_init(&g);
    layout_init(&s, &reference);           /* reference holds only the static lines */
    layout_init(&s, &g.canvas);
    render(&s, &g.canvas, &p, NULL);
    for (int y = 0; y < CANVAS_HEIGHT; y++) {
        for (int x = 0; x < CANVAS_WIDTH; x++) {
            bool inside = false;
            for (size_t i = 0; i < sizeof(rects) / sizeof(rects[0]); i++) {
                inside |= (x >= rects[i].x && x < rects[i].x + rects[i].w &&
                           y >= rects[i].y && y < rects[i].y + rects[i].h);
            }
            if (!inside) {
                TEST_ASSERT_EQUAL_HEX32(pixel(&reference, x, y), pixel(&g.canvas, x, y));
            }
        }
    }
    guarded_check(&g);
}

static void test_layout_placeholders_before_sync(void)
{
    layout_state_t s;
    canvas_t c, ref;
    display_payload_t p = sample_payload();
    rect_t seconds = LAYOUT_SECONDS_RECT;
    p.time_valid = false;
    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, seconds));     /* ":--" */

    memset(&ref, 0, sizeof(ref));
    font_draw_utf8(&ref, &font_6x9, 45, 22, ":--", 0x999999);
    for (int y = seconds.y; y < seconds.y + seconds.h; y++) {
        for (int x = seconds.x; x < seconds.x + seconds.w; x++) {
            TEST_ASSERT_EQUAL_HEX32(pixel(&ref, x, y), pixel(&c, x, y));
        }
    }
}

static int write_bmp24(const char *path, const canvas_t *c)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    uint8_t hdr[54] = { 'B', 'M' };
    uint32_t size = 54 + CANVAS_WIDTH * CANVAS_HEIGHT * 3;
    memcpy(&hdr[2], &size, 4);
    hdr[10] = 54; hdr[14] = 40; hdr[18] = CANVAS_WIDTH; hdr[22] = CANVAS_HEIGHT; hdr[26] = 1; hdr[28] = 24;
    fwrite(hdr, 1, sizeof(hdr), f);
    for (int y = CANVAS_HEIGHT - 1; y >= 0; y--) {
        for (int x = 0; x < CANVAS_WIDTH; x++) {
            uint32_t v = pixel(c, x, y);
            uint8_t bgr[3] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16) };
            fwrite(bgr, 1, 3, f);
        }
    }
    fclose(f);
    return 0;
}

/* Informational: renders the sample payload, saves it for human review and reports how far it
 * is from python_screen_sample/main_screen.bmp. The final look is judged on the real panel. */
static void test_layout_renders_sample_screen_for_review(void)
{
    layout_state_t s;
    canvas_t c;
    static uint8_t ref[64 * 64 * 3];
    char path[512];
    display_payload_t p = sample_payload();

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    snprintf(path, sizeof(path), "%s/tests/host/build/matrix_render.bmp", KRONOS_REPO_DIR);
    write_bmp24(path, &c);

    snprintf(path, sizeof(path), "%s/python_screen_sample/main_screen.bmp", KRONOS_REPO_DIR);
    if (read_bmp24_rgb(path, 64, ref) == 0) {
        int diff = 0;
        for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 64; x++) {
                uint32_t v = pixel(&c, x, y);
                const uint8_t *r = &ref[(y * 64 + x) * 3];
                diff += (v != (((uint32_t)r[0] << 16) | ((uint32_t)r[1] << 8) | r[2]));
            }
        }
        char msg[96];
        snprintf(msg, sizeof(msg), "pixels differing from main_screen.bmp: %d of 4096", diff);
        TEST_MESSAGE(msg);
    }
    TEST_ASSERT_GREATER_THAN_INT(0, count_lit(&c));
}

/* ── layout: temperature and icon ───────────────────────────────────────── */

static void test_layout_temperature_right_aligned_and_cleared(void)
{
    layout_state_t s;
    canvas_t c;
    display_payload_t p = sample_payload();
    rect_t temp = LAYOUT_TEMP_RECT;
    const float values[] = { 25.0f, 5.0f, -7.0f, 0.0f };
    int right_edge = -1;

    layout_init(&s, &c);
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        p.temperature = values[i];
        render(&s, &c, &p, NULL);
        bbox_t b = lit_bbox(&c, temp);
        if (right_edge < 0) {
            right_edge = b.x1;
        }
        TEST_ASSERT_EQUAL_INT(right_edge, b.x1);   /* degree mark keeps its position */
    }
    /* "0°" is 20 px wide: everything left of x=45 must have been cleared */
    TEST_ASSERT_EQUAL_INT(0, lit_in_rect(&c, (rect_t){ 25, 30, 20, 24 }));
}

static void test_layout_temperature_colours_and_unavailable(void)
{
    layout_state_t s;
    canvas_t c, ref;
    display_payload_t p = sample_payload();
    rect_t temp = LAYOUT_TEMP_RECT, icon = LAYOUT_WEATHER_ICON_RECT;

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    TEST_ASSERT_TRUE(lit_all_color(&c, temp, 0xFFFFFF));

    p.weather_state = DISPLAY_WEATHER_STALE;
    render(&s, &c, &p, NULL);
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, temp));
    TEST_ASSERT_TRUE(lit_all_color(&c, temp, 0x666666));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, icon));      /* last icon still shown */

    p.weather_state = DISPLAY_WEATHER_UNAVAILABLE;
    render(&s, &c, &p, NULL);
    TEST_ASSERT_EQUAL_INT(0, lit_in_rect(&c, icon));
    memset(&ref, 0, sizeof(ref));
    font_draw_utf8(&ref, &font_10x20, 65 - font_measure_utf8(&font_10x20, "--\xC2\xB0"), 41,
                   "--\xC2\xB0", 0xFFFFFF);
    TEST_ASSERT_EQUAL_INT(lit_in_rect(&ref, temp), lit_in_rect(&c, temp));
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, temp));
}

static void test_layout_icon_change_touches_only_icon(void)
{
    layout_state_t s;
    canvas_t c, before;
    rect_t dirty[LAYOUT_MAX_DIRTY];
    rect_t icon = LAYOUT_WEATHER_ICON_RECT;
    display_payload_t p = sample_payload();

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    before = c;

    strcpy(p.icon_code, "10n");
    int n = layout_render(&s, &c, &p, dirty);
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT(icon.x, dirty[0].x);
    TEST_ASSERT_EQUAL_INT(icon.y, dirty[0].y);
    TEST_ASSERT_EQUAL_MEMORY(&weather_icons[display_icon_index("10n")].rgb[0],
                             &c.px[((size_t)icon.y * CANVAS_WIDTH + (size_t)icon.x) * 3], 24 * 3);
    /* everything above the icon (all time fields) is untouched */
    TEST_ASSERT_EQUAL_MEMORY(before.px, c.px, (size_t)icon.y * CANVAS_WIDTH * 3);
}

static void test_layout_unknown_icon_is_blank(void)
{
    layout_state_t s;
    canvas_t c;
    rect_t icon = LAYOUT_WEATHER_ICON_RECT;
    display_payload_t p = sample_payload();

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, icon));
    strcpy(p.icon_code, "99x");
    render(&s, &c, &p, NULL);
    TEST_ASSERT_EQUAL_INT(0, lit_in_rect(&c, icon));
    strcpy(p.icon_code, "");
    render(&s, &c, &p, NULL);
    TEST_ASSERT_EQUAL_INT(0, lit_in_rect(&c, icon));
}

/* ── layout: status ─────────────────────────────────────────────────────── */

static void test_layout_status_icon_and_label(void)
{
    layout_state_t s;
    canvas_t c;
    display_payload_t p = sample_payload();
    rect_t label = LAYOUT_STATUS_LABEL_RECT;

    layout_init(&s, &c);
    for (int level = DISPLAY_STATUS_GRAY; level <= DISPLAY_STATUS_GREEN; level++) {
        p.status_level = (display_status_level_t)level;
        render(&s, &c, &p, NULL);
        for (int row = 0; row < STATUS_ICON_H; row++) {
            TEST_ASSERT_EQUAL_MEMORY(&status_icons[level].rgb[row * STATUS_ICON_W * 3],
                                     &c.px[((size_t)(58 + row) * CANVAS_WIDTH + 2) * 3],
                                     STATUS_ICON_W * 3);
        }
    }
    TEST_ASSERT_GREATER_THAN_INT(0, lit_in_rect(&c, label));
    TEST_ASSERT_TRUE(lit_all_color(&c, label, 0x666666));
}

static void test_layout_status_redraws_only_what_changed(void)
{
    layout_state_t s;
    canvas_t c;
    rect_t dirty[LAYOUT_MAX_DIRTY];
    rect_t icon_rect = LAYOUT_STATUS_ICON_RECT, label_rect = LAYOUT_STATUS_LABEL_RECT;
    display_payload_t p = sample_payload();

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);

    p.status_level = DISPLAY_STATUS_YELLOW;
    TEST_ASSERT_EQUAL_INT(1, layout_render(&s, &c, &p, dirty));
    TEST_ASSERT_EQUAL_INT(icon_rect.x, dirty[0].x);
    TEST_ASSERT_EQUAL_INT(icon_rect.y, dirty[0].y);

    strcpy(p.status_label, "no wifi");
    TEST_ASSERT_EQUAL_INT(1, layout_render(&s, &c, &p, dirty));
    TEST_ASSERT_EQUAL_INT(label_rect.x, dirty[0].x);
    TEST_ASSERT_EQUAL_INT(label_rect.y, dirty[0].y);
}

static void test_layout_long_status_label_is_clipped(void)
{
    layout_state_t s;
    guarded_canvas_t g;
    display_payload_t p = sample_payload();

    guarded_init(&g);
    layout_init(&s, &g.canvas);
    memset(p.status_label, 'W', DISPLAY_STATUS_LABEL_LEN - 1);   /* widest allowed label */
    p.status_label[DISPLAY_STATUS_LABEL_LEN - 1] = '\0';
    render(&s, &g.canvas, &p, NULL);
    guarded_check(&g);
    TEST_ASSERT_EQUAL_HEX32(0x696A6A, pixel(&g.canvas, 30, 55));   /* line above the label survives */
}

/* ── layout: stability ──────────────────────────────────────────────────── */

static void test_layout_identical_payloads_have_no_dirty_rects(void)
{
    layout_state_t s;
    canvas_t c;
    display_payload_t p = sample_payload();
    int n = 0;

    layout_init(&s, &c);
    render(&s, &c, &p, &n);
    TEST_ASSERT_GREATER_THAN_INT(0, n);
    render(&s, &c, &p, &n);
    TEST_ASSERT_EQUAL_INT(0, n);
}

static void test_layout_only_seconds_change_gives_one_dirty_rect(void)
{
    layout_state_t s;
    canvas_t c;
    rect_t dirty[LAYOUT_MAX_DIRTY];
    rect_t seconds = LAYOUT_SECONDS_RECT;
    display_payload_t p = sample_payload();

    layout_init(&s, &c);
    render(&s, &c, &p, NULL);
    p.local_time.tm_sec = 44;
    TEST_ASSERT_EQUAL_INT(1, layout_render(&s, &c, &p, dirty));
    TEST_ASSERT_EQUAL_INT(seconds.x, dirty[0].x);
    TEST_ASSERT_EQUAL_INT(seconds.y, dirty[0].y);
    TEST_ASSERT_EQUAL_INT(seconds.w, dirty[0].w);
    TEST_ASSERT_EQUAL_INT(seconds.h, dirty[0].h);
}

void run_matrix_render_tests(void)
{
    RUN_TEST(test_canvas_fill_inside);
    RUN_TEST(test_canvas_fill_clips_at_all_edges);
    RUN_TEST(test_canvas_draw_rgb888_clips);
    RUN_TEST(test_canvas_draw_rgb888_channel_order);
    RUN_TEST(test_font_digits_and_symbols_have_pixels);
    RUN_TEST(test_font_cyrillic_weekdays);
    RUN_TEST(test_font_unknown_glyph_is_skipped);
    RUN_TEST(test_font_never_reads_past_nul);
    RUN_TEST(test_font_draw_clips_to_canvas);
    RUN_TEST(test_font_clip_rect_limits_pixels);
    RUN_TEST(test_font_4x6_covers_printable_ascii);
    RUN_TEST(test_font_draw_returns_advance);
    RUN_TEST(test_assets_weather_icons_complete);
    RUN_TEST(test_assets_weather_icons_match_bmp_files);
    RUN_TEST(test_assets_status_icons_match_bmp_files);
    RUN_TEST(test_layout_static_lines);
    RUN_TEST(test_layout_fields_at_reference_positions);
    RUN_TEST(test_layout_nothing_drawn_outside_field_rects);
    RUN_TEST(test_layout_placeholders_before_sync);
    RUN_TEST(test_layout_renders_sample_screen_for_review);
    RUN_TEST(test_layout_temperature_right_aligned_and_cleared);
    RUN_TEST(test_layout_temperature_colours_and_unavailable);
    RUN_TEST(test_layout_icon_change_touches_only_icon);
    RUN_TEST(test_layout_unknown_icon_is_blank);
    RUN_TEST(test_layout_status_icon_and_label);
    RUN_TEST(test_layout_status_redraws_only_what_changed);
    RUN_TEST(test_layout_long_status_label_is_clipped);
    RUN_TEST(test_layout_identical_payloads_have_no_dirty_rects);
    RUN_TEST(test_layout_only_seconds_change_gives_one_dirty_rect);
}
