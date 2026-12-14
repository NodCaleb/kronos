/* font.c — UTF-8 text rendering with generated bitmap fonts (T010). */

#include "font.h"
#include <stddef.h>

#define CP_INVALID 0xFFFFFFFFu

/* Decode one code point; *used is always >= 1 for a non-NUL byte. Stops at NUL. */
static uint32_t utf8_next(const char *s, int *used)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t cp;
    int extra;

    *used = 1;
    if (p[0] < 0x80) {
        return p[0];
    } else if ((p[0] & 0xE0) == 0xC0) {
        cp = p[0] & 0x1Fu; extra = 1;
    } else if ((p[0] & 0xF0) == 0xE0) {
        cp = p[0] & 0x0Fu; extra = 2;
    } else if ((p[0] & 0xF8) == 0xF0) {
        cp = p[0] & 0x07u; extra = 3;
    } else {
        return CP_INVALID;
    }
    for (int i = 1; i <= extra; i++) {
        if ((p[i] & 0xC0) != 0x80) {   /* also catches NUL: never reads past the end */
            return CP_INVALID;
        }
        cp = (cp << 6) | (p[i] & 0x3Fu);
    }
    *used = extra + 1;
    return cp;
}

static const font_glyph_t *find_glyph(const matrix_font_t *f, uint32_t cp)
{
    int lo = 0;
    int hi = (int)f->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t code = f->glyphs[mid].code;
        if (code == cp) {
            return &f->glyphs[mid];
        }
        if (code < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return NULL;
}

static void draw_glyph(canvas_t *c, const matrix_font_t *f, const font_glyph_t *g,
                       int x, int baseline, uint32_t rgb, const rect_t *clip)
{
    int bpr = (g->w + 7) / 8;
    int top = baseline - g->dy - g->h;
    int left = x + g->dx;

    for (int row = 0; row < g->h; row++) {
        const uint8_t *bits = &f->bits[g->offset + row * bpr];
        for (int col = 0; col < g->w; col++) {
            if (!((bits[col / 8] >> (7 - (col % 8))) & 1)) {
                continue;
            }
            int px = left + col;
            int py = top + row;
            if (clip && (px < clip->x || py < clip->y ||
                         px >= clip->x + clip->w || py >= clip->y + clip->h)) {
                continue;
            }
            canvas_set_pixel(c, px, py, rgb);
        }
    }
}

int font_draw_utf8_clip(canvas_t *c, const matrix_font_t *f, int x, int y,
                        const char *utf8, uint32_t rgb, const rect_t *clip)
{
    if (c == NULL || f == NULL || utf8 == NULL) {
        return 0;
    }
    int baseline = y + f->ascent / 2;
    int cursor = 0;

    while (*utf8 != '\0') {
        int used;
        uint32_t cp = utf8_next(utf8, &used);
        utf8 += used;
        const font_glyph_t *g = (cp == CP_INVALID) ? NULL : find_glyph(f, cp);
        if (g == NULL) {
            continue;
        }
        draw_glyph(c, f, g, x + cursor, baseline, rgb, clip);
        cursor += g->advance;
    }
    return cursor;
}

int font_draw_utf8(canvas_t *c, const matrix_font_t *f, int x, int y,
                   const char *utf8, uint32_t rgb)
{
    return font_draw_utf8_clip(c, f, x, y, utf8, rgb, NULL);
}

int font_measure_utf8(const matrix_font_t *f, const char *utf8)
{
    if (f == NULL || utf8 == NULL) {
        return 0;
    }
    int width = 0;
    while (*utf8 != '\0') {
        int used;
        uint32_t cp = utf8_next(utf8, &used);
        utf8 += used;
        const font_glyph_t *g = (cp == CP_INVALID) ? NULL : find_glyph(f, cp);
        if (g != NULL) {
            width += g->advance;
        }
    }
    return width;
}
