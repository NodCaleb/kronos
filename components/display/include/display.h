#pragma once

/* display.h — public display API (backend chosen at build time via Kconfig).
 *
 * Purpose : render the payload on the selected display (LED matrix or OLED).
 * Public  : display_init(), display_render(), display_show_message(), display_set_brightness().
 * Tasks   : T005; backend implementations in display_oled.c and matrix/display_matrix.c.
 */

#include <stdbool.h>
#include <stdint.h>
#include "display_payload.h"

#ifdef ESP_PLATFORM
#  include "esp_err.h"
#elif !defined(KRONOS_HOST_ESP_ERR)
#  define KRONOS_HOST_ESP_ERR
   typedef int esp_err_t;
#  define ESP_OK         0
#  define ESP_FAIL       (-1)
#  define ESP_ERR_NO_MEM (-3)
#endif

/* Initialise the selected backend. Failure is non-fatal for the caller: afterwards
 * display_render() and display_show_message() are no-ops (LED matrix backend). */
esp_err_t display_init(void);

/* Render the payload; must not block or allocate. NULL is a no-op. */
void      display_render(const display_payload_t *payload);

/* Boot/error message screen; the next display_render() redraws the full layout. */
void      display_show_message(const char *line1, const char *line2);

/* Set the panel brightness (1-255, same unit as CONFIG_KRONOS_MATRIX_BRIGHTNESS); 0 is clamped
 * to 1. Thread-safe with respect to display_render(). No-op when the display failed to
 * initialise and on the OLED backend. */
void      display_set_brightness(uint8_t level);
