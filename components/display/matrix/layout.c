/* layout.c — reference layout, per-field caches and dirty rectangles (T018, T030, T032, T037). */

#include "layout.h"
#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "display_format.h"
#include "font.h"

#ifdef HOST_BUILD
#include "../../../tests/host/host_stubs.h"
#else
#include "esp_log.h"
#endif

static const char *TAG = "display";

static const char *const STATUS_NAMES[STATUS_ICON_COUNT] = { "gray", "yellow", "green" };

/* Store `text` in the cache; true if it differs from what was cached. */
static bool cache_text(char *cache, size_t cap, const char *text)
{
    if (strcmp(cache, text) == 0) {
        return false;
    }
    snprintf(cache, cap, "%s", text);
    return true;
}

/* Clear the field rectangle and draw `text`, clipped to that rectangle. */
static void draw_text_field(canvas_t *c, rect_t r, const matrix_font_t *font,
                            int x, int y, const char *text, uint32_t color)
{
    canvas_fill_rect(c, r.x, r.y, r.w, r.h, 0);
    font_draw_utf8_clip(c, font, x, y, text, color, &r);
}

void layout_init(layout_state_t *s, canvas_t *c)
{
    memset(s, 0, sizeof(*s));
    s->icon = -2;
    s->status_level = -1;
    memset(c, 0, sizeof(*c));
    canvas_fill_rect(c, LAYOUT_LINE_X, LAYOUT_LINE1_Y, LAYOUT_LINE1_W, 1, LAYOUT_COLOR_LINE_BLUE);
    canvas_fill_rect(c, LAYOUT_LINE_X, LAYOUT_LINE2_Y, LAYOUT_LINE2_W, 1, LAYOUT_COLOR_LINE_BLUE);
    canvas_fill_rect(c, LAYOUT_LINE_X, LAYOUT_LINE3_Y, LAYOUT_LINE3_W, 1, LAYOUT_COLOR_LINE_GRAY);
}

static int render_time_fields(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out)
{
    char buf[16];
    int n = 0;

    display_format_date(&p->local_time, p->time_valid, buf, sizeof(buf));
    if (cache_text(s->date, sizeof(s->date), buf)) {
        rect_t r = LAYOUT_DATE_RECT;
        draw_text_field(c, r, &font_6x12, LAYOUT_DATE_X, LAYOUT_DATE_Y, buf, LAYOUT_COLOR_WHITE);
        out[n++] = r;
    }
    display_format_weekday(&p->local_time, p->time_valid, buf, sizeof(buf));
    if (cache_text(s->weekday, sizeof(s->weekday), buf)) {
        rect_t r = LAYOUT_WEEKDAY_RECT;
        draw_text_field(c, r, &font_6x9, LAYOUT_WEEKDAY_X, LAYOUT_WEEKDAY_Y, buf, LAYOUT_COLOR_CYAN);
        out[n++] = r;
    }
    display_format_time_hm(&p->local_time, p->time_valid, buf, sizeof(buf));
    if (cache_text(s->time_hm, sizeof(s->time_hm), buf)) {
        rect_t r = LAYOUT_TIME_RECT;
        draw_text_field(c, r, &font_9x18b, LAYOUT_TIME_X, LAYOUT_TIME_Y, buf, LAYOUT_COLOR_WHITE);
        out[n++] = r;
    }
    display_format_time_sec(&p->local_time, p->time_valid, buf, sizeof(buf));
    if (cache_text(s->time_sec, sizeof(s->time_sec), buf)) {
        rect_t r = LAYOUT_SECONDS_RECT;
        draw_text_field(c, r, &font_6x9, LAYOUT_SECONDS_X, LAYOUT_SECONDS_Y, buf, LAYOUT_COLOR_SECONDS);
        out[n++] = r;
    }
    return n;
}

static int render_temperature(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out)
{
    char buf[12];
    bool available = (p->weather_state != DISPLAY_WEATHER_UNAVAILABLE);
    uint32_t color = (p->weather_state == DISPLAY_WEATHER_STALE) ? LAYOUT_COLOR_DIM : LAYOUT_COLOR_WHITE;

    display_format_temperature(p->temperature, available, buf, sizeof(buf));
    bool text_changed = cache_text(s->temp, sizeof(s->temp), buf);
    if (!text_changed && color == s->temp_color) {
        return 0;
    }
    s->temp_color = color;

    rect_t r = LAYOUT_TEMP_RECT;
    /* right-aligned so the degree mark keeps its position for shorter values */
    int x = LAYOUT_TEMP_RIGHT_X - font_measure_utf8(&font_10x20, buf);
    draw_text_field(c, r, &font_10x20, x, LAYOUT_TEMP_Y, buf, color);
    out[0] = r;
    return 1;
}

static int render_weather_icon(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out)
{
    bool available = (p->weather_state != DISPLAY_WEATHER_UNAVAILABLE);
    int idx = available ? display_icon_index(p->icon_code) : -1;

    if (available && idx < 0 && p->icon_code[0] != '\0' &&
        strncmp(s->warned_icon, p->icon_code, sizeof(s->warned_icon)) != 0) {
        ESP_LOGW(TAG, "unknown icon code \"%s\"", p->icon_code);
        snprintf(s->warned_icon, sizeof(s->warned_icon), "%s", p->icon_code);
    }
    if (idx == s->icon) {
        return 0;
    }
    if (idx >= 0) {
        ESP_LOGI(TAG, "weather icon -> %s", weather_icons[idx].code);
    }
    s->icon = idx;

    rect_t r = LAYOUT_WEATHER_ICON_RECT;
    canvas_fill_rect(c, r.x, r.y, r.w, r.h, 0);
    if (idx >= 0) {
        canvas_draw_rgb888(c, r.x, r.y, WEATHER_ICON_W, WEATHER_ICON_H, weather_icons[idx].rgb);
    }
    out[0] = r;
    return 1;
}

static int render_status(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out)
{
    int level = (int)p->status_level;
    int n = 0;
    if (level < 0 || level >= STATUS_ICON_COUNT) {
        level = DISPLAY_STATUS_GRAY;
    }
    bool level_changed = (level != s->status_level);
    bool label_changed = cache_text(s->status_label, sizeof(s->status_label), p->status_label);

    if (level_changed) {
        rect_t r = LAYOUT_STATUS_ICON_RECT;
        s->status_level = level;
        canvas_draw_rgb888(c, r.x, r.y, STATUS_ICON_W, STATUS_ICON_H, status_icons[level].rgb);
        out[n++] = r;
    }
    if (label_changed) {
        rect_t r = LAYOUT_STATUS_LABEL_RECT;
        draw_text_field(c, r, &font_4x6, LAYOUT_LABEL_X, LAYOUT_LABEL_Y, p->status_label, LAYOUT_COLOR_DIM);
        out[n++] = r;
    }
    if (level_changed || label_changed) {
        ESP_LOGI(TAG, "status -> %s \"%s\"", STATUS_NAMES[level], p->status_label);
    }
    return n;
}

int layout_render(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out)
{
    if (s == NULL || c == NULL || p == NULL || out == NULL) {
        return 0;
    }
    int n = render_time_fields(s, c, p, out);
    n += render_temperature(s, c, p, out + n);
    n += render_weather_icon(s, c, p, out + n);
    n += render_status(s, c, p, out + n);
    return n;
}
