/*
 * ESP32 Base Control
 *
 * Drives a mobile base (one drive motor, one steering motor) from a web page
 * served by the ESP32 over its own Wi-Fi access point. Commands arrive over a
 * WebSocket; the motors stop automatically if the page goes quiet.
 */
#include "control.h"
#include "esp_event.h"
#include "esp_log.h"
#include "motor.h"
#include "nvs_flash.h"
#include "web_server.h"
#include "wifi_ap.h"

static const char *TAG = "main";

void app_main(void)
{
    /* Motors first, so the outputs are low as early as possible. */
    ESP_ERROR_CHECK(motor_init());

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    ESP_ERROR_CHECK(control_start(web_server_broadcast_state));
    ESP_ERROR_CHECK(wifi_ap_start());
    ESP_ERROR_CHECK(web_server_start());

    ESP_LOGI(TAG, "ready: join \"%s\" and open http://192.168.4.1", CONFIG_BASE_WIFI_SSID);
}
