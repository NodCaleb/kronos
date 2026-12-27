/* light_sensor.c — ADC1 one-shot adapter for the photo-resistor divider (see light_sensor.h).
 *
 * Purpose : read the divider midpoint in millivolts (line-fitting calibration, linear fallback).
 * Tasks   : 003-dynamic-brightness T015.
 *
 * Only ADC1 is used: ADC2 conflicts with Wi-Fi. Several raw reads are averaged to suppress the
 * noise coupled in from the HUB75 signals.
 */

#include "light_sensor.h"
#include "brightness_ctrl.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

#define ADC_BITWIDTH      ADC_BITWIDTH_12
#define ADC_RAW_FULL      4095
#define RAW_SAMPLES       8

static const char *TAG = "ambient";

static adc_oneshot_unit_handle_t s_unit;
static adc_cali_handle_t         s_cali;
static adc_channel_t             s_channel;
static bool                      s_ready;

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
static adc_cali_handle_t create_calibration(void)
{
    adc_cali_handle_t handle = NULL;
    adc_cali_line_fitting_config_t cfg = {
        .unit_id  = ADC_UNIT_1,
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH,
    };
    if (adc_cali_create_scheme_line_fitting(&cfg, &handle) != ESP_OK) {
        return NULL;
    }
    return handle;
}
#else
static adc_cali_handle_t create_calibration(void)
{
    return NULL;
}
#endif

static void release_unit(void)
{
    if (s_unit != NULL) {
        adc_oneshot_del_unit(s_unit);
        s_unit = NULL;
    }
}

esp_err_t light_sensor_init(void)
{
    if (s_ready) {
        return ESP_OK;
    }

    adc_unit_t unit;
    esp_err_t err = adc_oneshot_io_to_channel(CONFIG_KRONOS_LIGHT_SENSOR_GPIO, &unit, &s_channel);
    if (err != ESP_OK || unit != ADC_UNIT_1) {
        ESP_LOGE(TAG, "GPIO%d is not an ADC1 input", CONFIG_KRONOS_LIGHT_SENSOR_GPIO);
        return ESP_ERR_INVALID_ARG;
    }

    if (s_unit == NULL) {
        adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = ADC_UNIT_1 };
        err = adc_oneshot_new_unit(&unit_cfg, &s_unit);
        if (err != ESP_OK) {
            return err;
        }
    }

    adc_oneshot_chan_cfg_t chan_cfg = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH };
    err = adc_oneshot_config_channel(s_unit, s_channel, &chan_cfg);
    if (err != ESP_OK) {
        release_unit();
        return err;
    }

    s_cali = create_calibration();
    if (s_cali == NULL) {
        ESP_LOGW(TAG, "ADC calibration unavailable, using a linear estimate");
    }
    s_ready = true;
    return ESP_OK;
}

esp_err_t light_sensor_read_mv(int *mv_out)
{
    if (!s_ready || mv_out == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    int sum = 0;
    for (int i = 0; i < RAW_SAMPLES; i++) {
        int raw = 0;
        esp_err_t err = adc_oneshot_read(s_unit, s_channel, &raw);
        if (err != ESP_OK) {
            return err;
        }
        sum += raw;
    }
    int raw = sum / RAW_SAMPLES;

    int mv = raw * BRIGHTNESS_MV_FULL_SCALE / ADC_RAW_FULL;
    if (s_cali != NULL) {
        esp_err_t err = adc_cali_raw_to_voltage(s_cali, raw, &mv);
        if (err != ESP_OK) {
            return err;
        }
    }
    if (mv < 0) {
        mv = 0;
    } else if (mv > BRIGHTNESS_MV_FULL_SCALE) {
        mv = BRIGHTNESS_MV_FULL_SCALE;
    }
#if CONFIG_KRONOS_LIGHT_SENSOR_INVERTED
    mv = BRIGHTNESS_MV_FULL_SCALE - mv;
#endif
    *mv_out = mv;
    return ESP_OK;
}
