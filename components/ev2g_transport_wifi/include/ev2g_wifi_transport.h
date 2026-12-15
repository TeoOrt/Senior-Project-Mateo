#ifndef EV2G_WIFI_TRANSPORT_H
#define EV2G_WIFI_TRANSPORT_H

#include <stddef.h>

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start Wi-Fi SoftAP + WebSocket/HTTP server (/ws + /).
 * On first client association or WS/HTTP frame, locks transport to WIFI.
 */
esp_err_t ev2g_wifi_transport_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

/**
 * Stop WebSocket/HTTP server and power down Wi-Fi SoftAP cleanly.
 */
esp_err_t ev2g_wifi_transport_stop(void);

/**
 * Asynchronously broadcast a live protocol frame upward to all connected
 * WebSocket clients (safe to call from telemetry_task).
 */
esp_err_t ev2g_wifi_transport_broadcast(const char *frame, size_t len);

#endif /* EV2G_WIFI_TRANSPORT_H */
