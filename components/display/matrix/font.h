#pragma once

/* font.h — bitmap font type and UTF-8 text renderer (pure C, host-testable).
 *
 * Purpose : draw text onto the canvas with the glyph tables generated from the sample's
 *           BDF fonts. Placement reproduces adafruit_display_text.Label: the (x, y) given
 *           to the draw call is the label origin, the baseline lies at y + ascent / 2 and a
 *           glyph's top-left is (x + cursor + dx, baseline - dy - height).
 * Public  : font_glyph_t, matrix_font_t, font_draw_utf8(), font_draw_utf8_clip(),
 *           font_measure_utf8().
 * Tasks   : T010.
 */

#include <stdint.h>
#include "canvas.h"

typedef struct {
    uint16_t code;     /* Unicode code point */
    uint8_t  w, h;     /* bitmap size in pixels */
    int8_t   dx, dy;   /* BDF bounding-box offset from origin / baseline */
    uint8_t  advance;  /* horizontal advance (DWIDTH) */
    uint16_t offset;   /* start of this glyph's rows in matrix_font_t.bits */
} font_glyph_t;

typedef struct {
    const font_glyph_t *glyphs;   /* sorted by code */
    uint16_t            count;
    const uint8_t      *bits;     /* rows of (w + 7) / 8 bytes, MSB first */
    uint8_t             ascent;
    uint8_t             descent;
    uint8_t             height;   /* font bounding box height */
} matrix_font_t;

/* Draw `utf8` with label origin (x, y); returns the advance width in pixels.
 * Unknown code points are skipped. Never reads past the NUL terminator. */
int font_draw_utf8(canvas_t *c, const matrix_font_t *f, int x, int y,
                   const char *utf8, uint32_t rgb);

/* Same, but pixels outside `clip` (and outside the canvas) are not written. */
int font_draw_utf8_clip(canvas_t *c, const matrix_font_t *f, int x, int y,
                        const char *utf8, uint32_t rgb, const rect_t *clip);

/* Advance width of `utf8` in pixels without drawing. */
int font_measure_utf8(const matrix_font_t *f, const char *utf8);
