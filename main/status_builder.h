#pragma once

#include <stddef.h>
#include "app_state.h"
#include "display_payload.h"   /* display_status_level_t */

#define STATUS_LABEL_LEN  DISPLAY_STATUS_LABEL_LEN   /* up to 8 characters + NUL */

/* Status icon colour and short label for the LED matrix footer. */
typedef struct {
    display_status_level_t level;
    char                   label[STATUS_LABEL_LEN];
} status_indicator_t;

/* Derive the display footer string from current wifi/time/weather state.
 * Priority order per data-model.md Status State Machine (SC-005). */
void build_status_string(const app_state_t *state, char *buf, size_t len);

/* Derive the LED matrix status indicator; first match wins (FR-014):
 *   time not synced        -> GRAY   "no sync"
 *   Wi-Fi not connected    -> YELLOW "no wifi"   (INIT, CONNECTING and OFFLINE alike)
 *   weather unavailable    -> YELLOW "no wx"
 *   weather stale          -> YELLOW "stale"
 *   otherwise              -> GREEN  "synced" */
void build_status_indicator(const app_state_t *state, status_indicator_t *out);
