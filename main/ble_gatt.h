#ifndef EV2G_BLE_GATT_H
#define EV2G_BLE_GATT_H

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the NimBLE GATT server and advertise EV2G BLE command/response service.
 * On first BLE client connection, locks the transport arbiter to BLE and powers
 * down Wi-Fi.
 */
esp_err_t ev2g_ble_gatt_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

/**
 * Stop advertising and shut down the NimBLE stack (called when Wi-Fi claims
 * the exclusive transport lock).
 */
esp_err_t ev2g_ble_gatt_stop(void);

#endif /* EV2G_BLE_GATT_H */
