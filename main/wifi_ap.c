/*
 * Wi-Fi access point, based on the ESP-IDF "softAP" example.
 */
#include "wifi_ap.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"

/* Catch invalid settings at build time rather than as a reboot loop. */
_Static_assert(sizeof(CONFIG_BASE_WIFI_SSID) > 1 && sizeof(CONFIG_BASE_WIFI_SSID) <= 33,
               "Wi-Fi SSID must be 1 to 32 characters");
_Static_assert(sizeof(CONFIG_BASE_WIFI_PASSWORD) == 1 ||
                   (sizeof(CONFIG_BASE_WIFI_PASSWORD) >= 9 && sizeof(CONFIG_BASE_WIFI_PASSWORD) <= 64),
               "Wi-Fi password must be empty (open network) or 8 to 63 characters");

static const char *TAG = "wifi_ap";

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;

    if (id == WIFI_EVENT_AP_STACONNECTED)
    {
        const wifi_event_ap_staconnected_t *event = data;
        ESP_LOGI(TAG, "device " MACSTR " joined, AID=%d", MAC2STR(event->mac), event->aid);
    }
    else if (id == WIFI_EVENT_AP_STADISCONNECTED)
    {
        const wifi_event_ap_stadisconnected_t *event = data;
        ESP_LOGI(TAG, "device " MACSTR " left, AID=%d", MAC2STR(event->mac), event->aid);
    }
}

esp_err_t wifi_ap_start(void)
{
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    if (esp_netif_create_default_wifi_ap() == NULL)
    {
        return ESP_FAIL;
    }

    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "wifi init");
    ESP_RETURN_ON_ERROR(
        esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL, NULL), TAG,
        "event handler");

    wifi_config_t config = {
        .ap = {
            .ssid           = CONFIG_BASE_WIFI_SSID,
            .ssid_len       = (uint8_t)(sizeof(CONFIG_BASE_WIFI_SSID) - 1),
            .channel        = CONFIG_BASE_WIFI_CHANNEL,
            .password       = CONFIG_BASE_WIFI_PASSWORD,
            .max_connection = CONFIG_BASE_WIFI_MAX_CLIENTS,
#ifdef CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT
            /* WPA2/WPA3 mixed mode, so phones without WPA3 can still join. */
            .authmode    = WIFI_AUTH_WPA2_WPA3_PSK,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
#else
            .authmode = WIFI_AUTH_WPA2_PSK,
#endif
            .pmf_cfg = {
                .capable  = true,
                .required = false,
            },
        },
    };
    if (sizeof(CONFIG_BASE_WIFI_PASSWORD) == 1)
    {
        config.ap.authmode = WIFI_AUTH_OPEN;
        ESP_LOGW(TAG, "no password set, the network is open");
    }

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &config), TAG, "config");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start");

    ESP_LOGI(TAG, "access point \"%s\" started on channel %d", CONFIG_BASE_WIFI_SSID, CONFIG_BASE_WIFI_CHANNEL);
    return ESP_OK;
}
