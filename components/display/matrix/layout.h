#pragma once

/* layout.h — reference screen layout and dirty-rectangle renderer (pure C, host-testable).
 *
 * Purpose : own every on-screen field of the 64x64 reference layout (positions, fonts,
 *           colours), keep a per-field cache of what is drawn and redraw only fields whose
 *           value changed, reporting the touched rectangles so the caller can blit them.
 * Public  : layout_state_t, layout_init(), layout_render(), LAYOUT_* constants.
 * Tasks   : T018 (date/weekday/time), T030/T032 (temperature, icon), T037 (status).
 *
 * Positions come from python_screen_sample/code.py; text origins follow the
 * adafruit_display_text.Label convention (see font.h). Each field owns a clear rectangle
 * that never overlaps another field or a static line, so a redraw cannot damage neighbours.
 */

#include <stdbool.h>
#include "canvas.h"
#include "display_payload.h"

/* Text origins (Label x, y) */
#define LAYOUT_DATE_X       2
#define LAYOUT_DATE_Y       4
#define LAYOUT_WEEKDAY_X    51
#define LAYOUT_WEEKDAY_Y    14
#define LAYOUT_TIME_X       1
#define LAYOUT_TIME_Y       18
#define LAYOUT_SECONDS_X    45
#define LAYOUT_SECONDS_Y    22
#define LAYOUT_TEMP_RIGHT_X 65   /* temperature text ends here (x = 25 for "+25°") */
#define LAYOUT_TEMP_Y       41
#define LAYOUT_LABEL_X      8
#define LAYOUT_LABEL_Y      60

/* Bitmaps */
#define LAYOUT_WEATHER_ICON_X  1
#define LAYOUT_WEATHER_ICON_Y  30
#define LAYOUT_STATUS_ICON_X   2
#define LAYOUT_STATUS_ICON_Y   58

/* Field clear rectangles {x, y, w, h} */
#define LAYOUT_DATE_RECT         { 0,  0, 64, 11 }
#define LAYOUT_WEEKDAY_RECT      { 46, 11, 18,  8 }
#define LAYOUT_TIME_RECT         { 0, 13, 46, 14 }
#define LAYOUT_SECONDS_RECT      { 46, 19, 18,  8 }
#define LAYOUT_TEMP_RECT         { 25, 30, 39, 24 }
#define LAYOUT_WEATHER_ICON_RECT { 1, 30, 24, 24 }
#define LAYOUT_STATUS_ICON_RECT  { 2, 58,  4,  4 }
#define LAYOUT_STATUS_LABEL_RECT { 8, 56, 56,  8 }

/* Static separator lines {x, y, w} drawn once */
#define LAYOUT_LINE1_Y  12
#define LAYOUT_LINE1_W  43
#define LAYOUT_LINE2_Y  27
#define LAYOUT_LINE2_W  60
#define LAYOUT_LINE3_Y  55
#define LAYOUT_LINE3_W  60
#define LAYOUT_LINE_X   2

/* Colours 0xRRGGBB */
#define LAYOUT_COLOR_WHITE     0xFFFFFF
#define LAYOUT_COLOR_CYAN      0x00FFFF
#define LAYOUT_COLOR_SECONDS   0x999999
#define LAYOUT_COLOR_DIM       0x666666   /* stale temperature, status label */
#define LAYOUT_COLOR_LINE_BLUE 0x639BFF
#define LAYOUT_COLOR_LINE_GRAY 0x696A6A

#define LAYOUT_MAX_DIRTY  8   /* date, weekday, time, seconds, temperature, icon, status icon, label */

typedef struct {
    char     date[12];
    char     weekday[8];
    char     time_hm[8];
    char     time_sec[8];
    char     temp[12];
    uint32_t temp_color;
    int      icon;                              /* -2 = never rendered, -1 = blank */
    int      status_level;                      /* -1 = never rendered */
    char     status_label[DISPLAY_STATUS_LABEL_LEN];
    char     warned_icon[DISPLAY_ICON_CODE_LEN];  /* last unknown icon code already reported */
} layout_state_t;

/* Clear the canvas, draw the static lines and invalidate every field cache. */
void layout_init(layout_state_t *s, canvas_t *c);

/* Redraw changed fields into `c`; writes up to LAYOUT_MAX_DIRTY rectangles to `out` and
 * returns how many. Identical consecutive payloads return 0. */
int layout_render(layout_state_t *s, canvas_t *c, const display_payload_t *p, rect_t *out);
