#pragma once

/* panel.h — LED matrix panel adapter interface.
 *
 * Purpose : the only boundary between the portable renderer and the HUB75 DMA driver.
 *           The one implementation is panel_hub75.cpp; host tests supply a stub.
 * Public  : panel_init(), panel_blit_rgb888(), panel_clear(), panel_set_brightness().
 * Tasks   : T011; panel_set_brightness for dynamic brightness (003).
 */

#include <stdint.h>
#include "display.h"   /* esp_err_t (portable) */

#ifdef __cplusplus
extern "C" {
#endif

/* Configure (pins, rotation, FM6126A init, brightness) and start the panel refresh. */
esp_err_t panel_init(void);

/* Copy a w*h region of the canvas (rows `stride_bytes` apart, RGB888) to (x, y). */
void panel_blit_rgb888(int x, int y, int w, int h, const uint8_t *rgb, int stride_bytes);

/* Turn every pixel off. */
void panel_clear(void);

/* Apply brightness 1-255 to the panel (0 is clamped to 1: the driver treats 0 as "off").
 * Safe to call from any task; serialised with blit/clear. No-op before panel_init(). */
void panel_set_brightness(uint8_t level);

#ifdef __cplusplus
}
#endif
