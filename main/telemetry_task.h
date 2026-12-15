#ifndef EV2G_TELEMETRY_TASK_H
#define EV2G_TELEMETRY_TASK_H

#include "esp_err.h"
#include "ev2g_protocol.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the periodic ADC telemetry, safety interlock, and upward streaming
 * supervisor task (250 ms cadence, subscribed to esp_task_wdt).
 */
esp_err_t ev2g_telemetry_task_start(
    ev2g_controller_t *controller,
    const ev2g_push_sink_t *push_sink,
    SemaphoreHandle_t lock
);

#endif /* EV2G_TELEMETRY_TASK_H */
