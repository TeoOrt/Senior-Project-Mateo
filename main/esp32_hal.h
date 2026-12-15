#ifndef EV2G_ESP32_HAL_H
#define EV2G_ESP32_HAL_H

#include "esp_err.h"
#include "ev2g_hal.h"

/**
 * Initialize ESP32 GPIO outputs and ADC1 oneshot channels, and populate the
 * ev2g_hal_t interface. All relay outputs start LOW before returning.
 */
esp_err_t esp32_hal_init(ev2g_hal_t *out_hal);

#endif /* EV2G_ESP32_HAL_H */
