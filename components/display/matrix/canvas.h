#pragma once

/* canvas.h — 64x64 RGB888 shadow framebuffer (pure C, host-testable).
 *
 * Purpose : single source of truth for what is on the LED matrix; every draw call
 *           clips to the canvas bounds so callers can never write outside it.
 * Public  : canvas_t, rect_t, canvas_fill_rect(), canvas_set_pixel(), canvas_draw_rgb888().
 * Tasks   : T009.
 */

#include <stdint.h>

#define CANVAS_WIDTH   64
#define CANVAS_HEIGHT  64

typedef struct {
    uint8_t px[CANVAS_WIDTH * CANVAS_HEIGHT * 3];  /* row-major, R,G,B per pixel */
} canvas_t;

typedef struct {
    int x, y, w, h;
} rect_t;

/* Fill a rectangle with 0xRRGGBB; the part outside the canvas is ignored. */
void canvas_fill_rect(canvas_t *c, int x, int y, int w, int h, uint32_t rgb);

/* Set one pixel; out-of-bounds coordinates are ignored. */
void canvas_set_pixel(canvas_t *c, int x, int y, uint32_t rgb);

/* Copy a tightly packed top-down RGB888 image (w*h*3 bytes) to (x, y), clipped. */
void canvas_draw_rgb888(canvas_t *c, int x, int y, int w, int h, const uint8_t *rgb);
