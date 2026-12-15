#ifndef EV2G_TELEMETRY_TASK_H
#define EV2G_TELEMETRY_TASK_H

#include "esp_err.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the periodic ADC telemetry & safety interlock supervisor task.
 * Subscribes itself to the ESP-IDF Task Watchdog Timer (esp_task_wdt).
 */
esp_err_t ev2g_telemetry_task_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);

#endif /* EV2G_TELEMETRY_TASK_H */
