/* panel_hub75.cpp — esp-hub75 (I2S DMA) adapter; the only file that includes the driver (T011).
 *
 * set_brightness() rewrites the output-enable bits inside the same DMA words that draw_pixels()
 * writes, so blit/clear/set_brightness are serialised with one mutex. */

#include "panel.h"
#include <new>
#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hub75.h"

static const char *TAG = "panel";

static Hub75Driver      *s_driver = nullptr;
static SemaphoreHandle_t s_lock   = nullptr;

extern "C" esp_err_t panel_init(void)
{
    if (s_driver != nullptr) {
        return ESP_OK;
    }

    if (s_lock == nullptr) {
        s_lock = xSemaphoreCreateMutex();
        if (s_lock == nullptr) {
            return ESP_ERR_NO_MEM;
        }
    }

    Hub75Config cfg{};
    cfg.panel_width   = CONFIG_KRONOS_MATRIX_WIDTH;
    cfg.panel_height  = CONFIG_KRONOS_MATRIX_HEIGHT;
    cfg.scan_wiring   = Hub75ScanWiring::STANDARD_TWO_SCAN;
    cfg.shift_driver  = Hub75ShiftDriver::FM6126A;
    cfg.row_decoder   = Hub75RowDecoder::BINARY;
    cfg.rotation      = static_cast<Hub75Rotation>(CONFIG_KRONOS_MATRIX_ROTATION);
    cfg.brightness    = CONFIG_KRONOS_MATRIX_BRIGHTNESS;
    cfg.double_buffer = false;

    cfg.pins.r1  = CONFIG_KRONOS_MATRIX_PIN_R1;
    cfg.pins.g1  = CONFIG_KRONOS_MATRIX_PIN_G1;
    cfg.pins.b1  = CONFIG_KRONOS_MATRIX_PIN_B1;
    cfg.pins.r2  = CONFIG_KRONOS_MATRIX_PIN_R2;
    cfg.pins.g2  = CONFIG_KRONOS_MATRIX_PIN_G2;
    cfg.pins.b2  = CONFIG_KRONOS_MATRIX_PIN_B2;
    cfg.pins.a   = CONFIG_KRONOS_MATRIX_PIN_A;
    cfg.pins.b   = CONFIG_KRONOS_MATRIX_PIN_B;
    cfg.pins.c   = CONFIG_KRONOS_MATRIX_PIN_C;
    cfg.pins.d   = CONFIG_KRONOS_MATRIX_PIN_D;
    cfg.pins.e   = CONFIG_KRONOS_MATRIX_PIN_E;
    cfg.pins.lat = CONFIG_KRONOS_MATRIX_PIN_LAT;
    cfg.pins.oe  = CONFIG_KRONOS_MATRIX_PIN_OE;
    cfg.pins.clk = CONFIG_KRONOS_MATRIX_PIN_CLK;

    Hub75Driver *driver = new (std::nothrow) Hub75Driver(cfg);
    if (driver == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    if (!driver->begin()) {
        delete driver;
        return ESP_FAIL;
    }
    s_driver = driver;
    ESP_LOGI(TAG, "HUB75 driver started (%ux%u)", (unsigned)driver->get_width(),
             (unsigned)driver->get_height());
    return ESP_OK;
}

extern "C" void panel_blit_rgb888(int x, int y, int w, int h, const uint8_t *rgb, int stride_bytes)
{
    if (s_driver == nullptr || rgb == nullptr || x < 0 || y < 0 || w <= 0 || h <= 0) {
        return;
    }
    /* draw_pixels expects tightly packed rows, the canvas rows are stride_bytes apart */
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int row = 0; row < h; row++) {
        s_driver->draw_pixels((uint16_t)x, (uint16_t)(y + row), (uint16_t)w, 1,
                              rgb + (size_t)row * (size_t)stride_bytes,
                              Hub75PixelFormat::RGB888);
    }
    xSemaphoreGive(s_lock);
}

extern "C" void panel_clear(void)
{
    if (s_driver != nullptr) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_driver->clear();
        xSemaphoreGive(s_lock);
    }
}

extern "C" void panel_set_brightness(uint8_t level)
{
    if (s_driver == nullptr) {
        return;
    }
    if (level == 0) {
        level = 1;   /* the driver treats 0 as "display off" */
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_driver->set_brightness(level);
    xSemaphoreGive(s_lock);
}
