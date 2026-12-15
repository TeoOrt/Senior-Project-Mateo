#ifndef EV2G_BLE_TRANSPORT_H
#define EV2G_BLE_TRANSPORT_H

#include <stddef.h>

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the NimBLE GATT server and advertise EV2G BLE command/telemetry service.
 * On first BLE client connect or GATT write, locks transport to BLE.
 */
esp_err_t ev2g_ble_transport_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

/**
 * Stop advertising and shut down the NimBLE stack cleanly.
 */
esp_err_t ev2g_ble_transport_stop(void);

/**
 * Push a live protocol frame upward to the subscribed BLE central via GATT
 * Notification (safe to call from telemetry_task).
 */
esp_err_t ev2g_ble_transport_notify(const char *frame, size_t len);

#endif /* EV2G_BLE_TRANSPORT_H */
