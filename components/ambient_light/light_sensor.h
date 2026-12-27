#pragma once

/* light_sensor.h — ADC1 adapter for the photo-resistor voltage divider (internal to the component).
 *
 * Purpose : read the divider midpoint in calibrated millivolts, oriented so that more light
 *           always means a higher value.
 * Public  : light_sensor_init(), light_sensor_read_mv().
 * Tasks   : 003-dynamic-brightness T005, T015.
 */

#include "esp_err.h"

/* Configure the ADC1 unit and channel for CONFIG_KRONOS_LIGHT_SENSOR_GPIO. Safe to call again
 * after a failure. */
esp_err_t light_sensor_init(void);

/* Read the sensor: 0..3100 mV, already inverted when CONFIG_KRONOS_LIGHT_SENSOR_INVERTED.
 * Returns an error when the ADC is not initialised or the read fails. */
esp_err_t light_sensor_read_mv(int *mv_out);
