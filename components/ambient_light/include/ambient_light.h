#pragma once

/* ambient_light.h — dynamic display brightness from a photo resistor.
 *
 * Purpose : sample the light sensor on an ADC1 pin and tell the display which brightness to use.
 * Public  : ambient_light_start().
 * Tasks   : 003-dynamic-brightness T004; compiled only when CONFIG_KRONOS_AUTO_BRIGHTNESS is set.
 */

#include <stdint.h>
#include "esp_err.h"

/* Called from ambient_light_task (and once from ambient_light_start) with the level 1-255. */
typedef void (*ambient_light_apply_fn)(uint8_t level);

/* Initialise the ADC sensor, take the first sample, apply the resulting level through `apply`
 * (synchronously, before returning) and start ambient_light_task (priority 2, 3 KB stack).
 * If the ADC cannot be initialised, applies the fallback level, logs a warning and still starts
 * the task so it can recover; returns ESP_OK in that case.
 * Returns ESP_ERR_INVALID_ARG if `apply` is NULL or the configuration is invalid, and
 * ESP_ERR_NO_MEM if the task cannot be created. Call once. */
esp_err_t ambient_light_start(ambient_light_apply_fn apply);
