/* ambient_light.c — ambient_light_task: sample the photo resistor, drive the display brightness.
 *
 * Purpose : build the controller policy from Kconfig, sample every SAMPLE_PERIOD_MS and call the
 *           apply callback only when the level changes.
 * Public  : ambient_light_start() (see ambient_light.h).
 * Tasks   : 003-dynamic-brightness T016, T022, T024, T029.
 *
 * Task: ambient_light_task, priority 2, 3 KB stack (below the clock and network tasks).
 * Runs once per start; all state is static (no heap).
 */

#include "ambient_light.h"
#include "ambient_light_config.h"
#include "brightness_ctrl.h"
#include "light_sensor.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SAMPLE_PERIOD_MS     50
#define TASK_STACK_BYTES     3072
#define TASK_PRIORITY        2
#define SENSOR_RETRY_SAMPLES (1000 / SAMPLE_PERIOD_MS)   /* retry a failed ADC init once a second */
#define CALIBRATION_SAMPLES  (1000 / SAMPLE_PERIOD_MS)   /* calibration log once a second */
#define ALPHA_Q8             (256 * SAMPLE_PERIOD_MS / (CONFIG_KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS + SAMPLE_PERIOD_MS))

static const char *TAG = "ambient";

static brightness_ctrl_t      s_ctrl;
static ambient_light_apply_fn s_apply;
static bool                   s_sensor_ready;
static bool                   s_fault_reported;

static brightness_cfg_t policy_from_kconfig(void)
{
    brightness_cfg_t cfg = {
        .min_level      = CONFIG_KRONOS_AUTO_BRIGHTNESS_MIN,
        .max_level      = CONFIG_KRONOS_AUTO_BRIGHTNESS_MAX,
        .fallback_level = CONFIG_KRONOS_MATRIX_BRIGHTNESS,
        .dark_mv        = CONFIG_KRONOS_LIGHT_DARK_MV,
        .bright_mv      = CONFIG_KRONOS_LIGHT_BRIGHT_MV,
        .alpha_q8       = ALPHA_Q8,
    };
    return cfg;
}

#if CONFIG_KRONOS_LIGHT_SENSOR_INVERTED
#define LIGHT_SENSOR_INVERTED 1
#else
#define LIGHT_SENSOR_INVERTED 0
#endif

static void log_settings(const brightness_cfg_t *cfg)
{
    ESP_LOGI(TAG, "dynamic brightness on GPIO%d: level %u..%u, %u..%u mV, inverted=%d, response=%d ms",
             CONFIG_KRONOS_LIGHT_SENSOR_GPIO, (unsigned)cfg->min_level, (unsigned)cfg->max_level,
             (unsigned)cfg->dark_mv, (unsigned)cfg->bright_mv,
             LIGHT_SENSOR_INVERTED, CONFIG_KRONOS_AUTO_BRIGHTNESS_RESPONSE_MS);
}

/* One reading: false when the ADC is unusable or the read failed. */
static bool read_sensor(int *mv)
{
    return s_sensor_ready && light_sensor_read_mv(mv) == ESP_OK;
}

static void handle_events(unsigned events)
{
    if (events & BRIGHTNESS_EVT_FAULT_ENTERED) {
        if (!s_fault_reported) {
            ESP_LOGW(TAG, "light sensor unusable, using fixed brightness %u",
                     (unsigned)brightness_ctrl_level(&s_ctrl));
        }
        s_fault_reported = true;
    }
    if (events & BRIGHTNESS_EVT_FAULT_CLEARED) {
        ESP_LOGI(TAG, "light sensor recovered, dynamic brightness resumed");
        s_fault_reported = false;
    }
    if (events & (BRIGHTNESS_EVT_LEVEL_CHANGED | BRIGHTNESS_EVT_FAULT_ENTERED | BRIGHTNESS_EVT_FAULT_CLEARED)) {
        ESP_LOGD(TAG, "brightness level %u", (unsigned)brightness_ctrl_level(&s_ctrl));
        s_apply(brightness_ctrl_level(&s_ctrl));
    }
}

#if CONFIG_KRONOS_LIGHT_CALIBRATION_LOG
static void log_calibration(int tick, bool ok, int mv)
{
    if (tick % CALIBRATION_SAMPLES == 0) {
        ESP_LOGI(TAG, "mv=%d filtered=%u level=%u%s", ok ? mv : -1,
                 (unsigned)(s_ctrl.filtered_q8 >> 8), (unsigned)brightness_ctrl_level(&s_ctrl),
                 ok ? "" : " (read failed)");
    }
}
#else
static void log_calibration(int tick, bool ok, int mv)
{
    (void)tick;
    (void)ok;
    (void)mv;
}
#endif

static void ambient_light_task(void *arg)
{
    (void)arg;
    int tick = 0;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
        tick++;

        if (!s_sensor_ready && tick % SENSOR_RETRY_SAMPLES == 0) {
            s_sensor_ready = light_sensor_init() == ESP_OK;
        }
        int  mv = 0;
        bool ok = read_sensor(&mv);
        handle_events(brightness_ctrl_update(&s_ctrl, ok, mv));
        log_calibration(tick, ok, mv);
    }
}

esp_err_t ambient_light_start(ambient_light_apply_fn apply)
{
    brightness_cfg_t cfg = policy_from_kconfig();

    if (apply == NULL || !brightness_cfg_valid(&cfg)) {
        ESP_LOGE(TAG, "invalid ambient light configuration");
        return ESP_ERR_INVALID_ARG;
    }
    s_apply = apply;
    brightness_ctrl_init(&s_ctrl, &cfg);
    log_settings(&cfg);

    esp_err_t err = light_sensor_init();
    s_sensor_ready = err == ESP_OK;

    int mv = 0;
    if (read_sensor(&mv)) {
        brightness_ctrl_update(&s_ctrl, true, mv);
    } else {
        ESP_LOGW(TAG, "light sensor unavailable at start (init: %s), using fixed brightness %u",
                 esp_err_to_name(err), (unsigned)cfg.fallback_level);
        s_fault_reported = true;
    }
    s_apply(brightness_ctrl_level(&s_ctrl));

    if (xTaskCreate(ambient_light_task, "ambient_light", TASK_STACK_BYTES, NULL, TASK_PRIORITY,
                    NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
