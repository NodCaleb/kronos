#pragma once

/* payload_builder.h — turns a shared-state snapshot into the display payload.
 *
 * Purpose : single place where app_state is mapped to display_payload_t, for both display
 *           backends (legacy OLED strings and raw LED matrix values). Host-testable.
 * Public  : build_display_payload().
 * Tasks   : T020 (time, OLED fields), T031 (temperature, weather state, icon), T038 (status).
 */

#include "app_state.h"
#include "display_payload.h"

/* Fill every field of `out` from `state`. Never blocks and never allocates. */
void build_display_payload(const app_state_t *state, display_payload_t *out);
