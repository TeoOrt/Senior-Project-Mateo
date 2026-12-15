#ifndef EV2G_WIFI_AP_H
#define EV2G_WIFI_AP_H

#include "esp_err.h"

/**
 * Start the ESP32 Wi-Fi SoftAP using Kconfig settings (CONFIG_EV2G_WIFI_*).
 */
esp_err_t ev2g_wifi_ap_start(void);

#endif /* EV2G_WIFI_AP_H */
