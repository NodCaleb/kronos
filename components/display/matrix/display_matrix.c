/* display_matrix.c — LED matrix display backend (T019, T041).
 *
 * Purpose : implement display.h on the 64x64 HUB75 panel: keep a shadow canvas, let the
 *           layout redraw only changed fields and blit just those rectangles.
 * Public  : display_init(), display_render(), display_show_message(), display_set_brightness()
 *           (see display.h).
 * Tasks   : T019; heap logging T041.
 *
 * display_init() failing is non-fatal: the module stays inactive and the other two calls
 * become no-ops, so the clock, Wi-Fi, NTP and weather keep running without a display.
 */

#include <stdio.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#define ERR_NAME(e)  esp_err_to_name(e)
#define NOW_US()     esp_timer_get_time()
#else
#include "../../../tests/host/host_stubs.h"
#define ERR_NAME(e)  "error"
#define NOW_US()     0
#endif

#include "display.h"
#include "panel.h"
#include "layout.h"
#include "assets.h"
#include "font.h"

#define MESSAGE_CHARS_PER_ROW  16   /* 64 px / 4 px glyph advance */
#define MESSAGE_ROW_STEP       7
#define MESSAGE_COLOR          0xFFFFFF

static const char *TAG = "display";

static canvas_t       s_canvas;
static layout_state_t s_layout;
static bool           s_ready;
static bool           s_message_shown;   /* a message replaced the layout: redraw it fully */
static bool           s_first_render_pending;
static long long      s_init_start_us;

static void blit_rect(const rect_t *r)
{
    panel_blit_rgb888(r->x, r->y, r->w, r->h,
                      &s_canvas.px[((size_t)r->y * CANVAS_WIDTH + (size_t)r->x) * 3],
                      CANVAS_WIDTH * 3);
}

static void blit_all(void)
{
    rect_t all = { 0, 0, CANVAS_WIDTH, CANVAS_HEIGHT };
    blit_rect(&all);
}

static void log_initialised(void)
{
#ifdef ESP_PLATFORM
    ESP_LOGI(TAG, "LED matrix initialised (%dx%d, rot=%d, depth=%d, free_int=%u largest=%u)",
             CANVAS_WIDTH, CANVAS_HEIGHT, CONFIG_KRONOS_MATRIX_ROTATION, CONFIG_HUB75_BIT_DEPTH,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
#else
    ESP_LOGI(TAG, "LED matrix initialised");
#endif
}

/* Draw `text` in rows of at most MESSAGE_CHARS_PER_ROW characters starting at *y. */
static void draw_wrapped(const char *text, int *y)
{
    char row[MESSAGE_CHARS_PER_ROW + 1];
    size_t len = text ? strlen(text) : 0;

    for (size_t pos = 0; pos < len; pos += MESSAGE_CHARS_PER_ROW) {
        size_t n = len - pos;
        if (n > MESSAGE_CHARS_PER_ROW) {
            n = MESSAGE_CHARS_PER_ROW;
        }
        memcpy(row, text + pos, n);
        row[n] = '\0';
        font_draw_utf8(&s_canvas, &font_4x6, 0, *y, row, MESSAGE_COLOR);
        *y += MESSAGE_ROW_STEP;
    }
}

esp_err_t display_init(void)
{
    s_init_start_us = NOW_US();
    s_ready = false;

    esp_err_t err = panel_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "panel_init failed: %s", ERR_NAME(err));
        return err;
    }
    s_ready = true;
    s_first_render_pending = true;
    log_initialised();

    layout_init(&s_layout, &s_canvas);
    display_show_message("Kronos v0.1.0", "Starting...");
    return ESP_OK;
}

void display_render(const display_payload_t *payload)
{
    rect_t dirty[LAYOUT_MAX_DIRTY];

    if (!s_ready || payload == NULL) {
        return;
    }
    bool full = s_message_shown;
    if (full) {
        layout_init(&s_layout, &s_canvas);
        s_message_shown = false;
    }
    int n = layout_render(&s_layout, &s_canvas, payload, dirty);
    if (full) {
        blit_all();
    } else {
        for (int i = 0; i < n; i++) {
            blit_rect(&dirty[i]);
        }
    }
    if (s_first_render_pending) {
        s_first_render_pending = false;
        ESP_LOGI(TAG, "first full render %lld ms after display_init",
                 (long long)((NOW_US() - s_init_start_us) / 1000));
    }
}

void display_set_brightness(uint8_t level)
{
    if (!s_ready) {
        return;
    }
    ESP_LOGD(TAG, "brightness -> %u", (unsigned)level);
    panel_set_brightness(level);
}

void display_show_message(const char *line1, const char *line2)
{
    if (!s_ready) {
        return;
    }
    memset(&s_canvas, 0, sizeof(s_canvas));
    int y = 20;
    draw_wrapped(line1, &y);
    draw_wrapped(line2, &y);
    blit_all();
    s_message_shown = true;
}
