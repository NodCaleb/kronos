#include <string.h>
#include <stdio.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "app_config.h"
#include "app_state.h"
#include "display.h"
#include "time_sync.h"
#include "sdkconfig.h"
#if CONFIG_KRONOS_AUTO_BRIGHTNESS
#include "ambient_light.h"
#endif
#include "error_handler.h"
#include "wifi_manager.h"
#include "weather_service.h"
#include "status_builder.h"
#include "payload_builder.h"

static const char *TAG = "main";

/* clock_task — priority 5, 6 KB stack; drives display every second */
static void clock_task(void *pvArg)
{
    (void)pvArg;
    app_state_t       snap;
    display_payload_t payload;

    memset(&snap,    0, sizeof(snap));
    memset(&payload, 0, sizeof(payload));

    while (1) {
        /* Keep app_state.local_time current from system clock */
        /* app_state_lock also serializes libc time() across tasks (avoids concurrent-first-call kernel lock corruption) */
        app_state_lock();
        time_t     now = time(NULL);
        struct tm  tm_local;
        localtime_r(&now, &tm_local);
        app_state_get()->local_time = tm_local;
        app_state_unlock();

        /* Snapshot shared state (5 ms timeout — never stalls display); on timeout the
         * previous snapshot is rendered again */
        (void)app_state_try_read(&snap, pdMS_TO_TICKS(5));
        build_display_payload(&snap, &payload);

        display_render(&payload);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    /* ── Module wiring order (Principle VI — main.c is sole wiring point) ──────
     * 1. app_state_init()          [app_state]    — mutex + shared state struct
     * 2. display_init()            [display]      — LED matrix (or OLED) + boot message
     * 2a. ambient_light_start()    [ambient_light] — optional (CONFIG_KRONOS_AUTO_BRIGHTNESS):
     *                                               photo resistor → display_set_brightness()
     * 3. app_config_load()         [app_config]   — NVS → device_config_t
     * 4. wifi_manager_init/start() [wifi_manager] — station mode + event group
     * 5. time_sync_init/start()    [time_sync]    — SNTP + ntp_task (waits WIFI_CONNECTED_BIT)
     * 6. weather_service_init/start() [weather_service] — HTTPS fetch + weather_task
     * 7. xTaskCreate(clock_task)   [main]         — drives display_render() every second
     * ─────────────────────────────────────────────────────────────────────── */
    ESP_LOGI("KRONOS", "Booting Kronos v0.1.0");

    esp_err_t ret = app_state_init();
    if (ret != ESP_OK) {
        error_handler_fatal(TAG, "app_state_init failed", ret);
    }

    /* display_init shows the boot message within 2 s (SC-001, Principle XI). A display failure
     * is not fatal: clock, Wi-Fi, NTP and weather keep running (SC-008). */
    ret = display_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "display_init failed (0x%x); continuing without a display", (unsigned)ret);
    }

#if CONFIG_KRONOS_AUTO_BRIGHTNESS
    /* A failure leaves the fixed CONFIG_KRONOS_MATRIX_BRIGHTNESS in place; never fatal. */
    ret = ambient_light_start(display_set_brightness);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ambient_light_start failed (0x%x); using fixed brightness", (unsigned)ret);
    }
#endif

    display_show_message("Loading config...", NULL);
    /* static: wifi_task/ntp_task/weather_task keep this pointer after app_main's task is deleted */
    static device_config_t config;
    ret = app_config_load(&config);
    if (ret != ESP_OK) {
        error_handler_fatal(TAG, "app_config_load failed", ret);
    }

    ret = wifi_manager_init(&config);
    if (ret != ESP_OK) {
        error_handler_fatal(TAG, "wifi_manager_init failed", ret);
    }
    display_show_message("Connecting Wi-Fi...", NULL);
    wifi_manager_start(); /* spawns wifi_task (priority 4) */

    ret = time_sync_init(&config);
    if (ret != ESP_OK) {
        error_handler_fatal(TAG, "time_sync_init failed", ret);
    }
    display_show_message("Syncing time...", NULL);
    time_sync_start(); /* spawns ntp_task (priority 3) */

    /* Pass shared state pointer to weather_service (pointer is stable after app_state_init) */
    app_state_lock();
    app_state_t *shared_state = app_state_get();
    app_state_unlock();
    ret = weather_service_init(&config, shared_state);
    if (ret != ESP_OK) {
        error_handler_fatal(TAG, "weather_service_init failed", ret);
    }
    weather_service_start(); /* spawns weather_task (priority 3) */

    xTaskCreatePinnedToCore(clock_task, "clock_task", 6144, NULL, 5, NULL, 0);
}
