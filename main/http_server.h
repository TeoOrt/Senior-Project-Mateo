#ifndef EV2G_HTTP_SERVER_H
#define EV2G_HTTP_SERVER_H

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the ESP-IDF HTTP server backed by ev2g_core routing and the embedded
 * web/index.html dashboard. Uses the caller-provided mutex to synchronize
 * access with the telemetry supervisor task.
 */
esp_err_t ev2g_http_server_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

/**
 * Stop the ESP-IDF HTTP server cleanly when Wi-Fi is powered down.
 */
esp_err_t ev2g_http_server_stop(void);

#endif /* EV2G_HTTP_SERVER_H */
