#ifndef WIFI_AP_H
#define WIFI_AP_H

#include "esp_err.h"

/* Starts a Wi-Fi access point using the settings in menuconfig. NVS and the
 * default event loop must already be initialised. */
esp_err_t wifi_ap_start(void);

#endif /* WIFI_AP_H */
