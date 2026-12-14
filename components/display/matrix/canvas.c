/* canvas.c — clipped drawing primitives for the 64x64 RGB888 canvas (T009). */

#include "canvas.h"
#include <stddef.h>

static void put_rgb(uint8_t *dst, uint32_t rgb)
{
    dst[0] = (uint8_t)(rgb >> 16);
    dst[1] = (uint8_t)(rgb >> 8);
    dst[2] = (uint8_t)rgb;
}

void canvas_set_pixel(canvas_t *c, int x, int y, uint32_t rgb)
{
    if (c == NULL || x < 0 || y < 0 || x >= CANVAS_WIDTH || y >= CANVAS_HEIGHT) {
        return;
    }
    put_rgb(&c->px[((size_t)y * CANVAS_WIDTH + (size_t)x) * 3], rgb);
}

void canvas_fill_rect(canvas_t *c, int x, int y, int w, int h, uint32_t rgb)
{
    if (c == NULL || w <= 0 || h <= 0) {
        return;
    }
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > CANVAS_WIDTH  ? CANVAS_WIDTH  : (x + w);
    int y1 = (y + h) > CANVAS_HEIGHT ? CANVAS_HEIGHT : (y + h);
    for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
            put_rgb(&c->px[((size_t)yy * CANVAS_WIDTH + (size_t)xx) * 3], rgb);
        }
    }
}

void canvas_draw_rgb888(canvas_t *c, int x, int y, int w, int h, const uint8_t *rgb)
{
    if (c == NULL || rgb == NULL || w <= 0 || h <= 0) {
        return;
    }
    for (int row = 0; row < h; row++) {
        int yy = y + row;
        if (yy < 0 || yy >= CANVAS_HEIGHT) {
            continue;
        }
        for (int col = 0; col < w; col++) {
            int xx = x + col;
            if (xx < 0 || xx >= CANVAS_WIDTH) {
                continue;
            }
            const uint8_t *src = &rgb[((size_t)row * (size_t)w + (size_t)col) * 3];
            uint8_t *dst = &c->px[((size_t)yy * CANVAS_WIDTH + (size_t)xx) * 3];
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
        }
    }
}
