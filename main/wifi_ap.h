#ifndef EV2G_WIFI_AP_H
#define EV2G_WIFI_AP_H

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the ESP32 Wi-Fi SoftAP using Kconfig settings (CONFIG_EV2G_WIFI_*).
 * On first station association, locks the transport arbiter to Wi-Fi and powers
 * down BLE.
 */
esp_err_t ev2g_wifi_ap_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

/**
 * Stop and deinitialize the Wi-Fi SoftAP (called when BLE claims the exclusive
 * transport lock).
 */
esp_err_t ev2g_wifi_ap_stop(void);

#endif /* EV2G_WIFI_AP_H */
