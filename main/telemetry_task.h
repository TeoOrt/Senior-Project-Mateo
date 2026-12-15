#ifndef EV2G_TELEMETRY_TASK_H
#define EV2G_TELEMETRY_TASK_H

#include "esp_err.h"
#include "ev2g_protocol.h"
#include "ev2g_relays.h"
#include "ev2g_rt_snapshot.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/**
 * Start the telemetry & upward streaming actor (250 ms tick via lib/ev2g_rt).
 * Updates the latest-wins snapshot bus and pushes frames to the locked
 * transport while feeding the ESP-IDF task watchdog.
 */
esp_err_t ev2g_telemetry_task_start(
    ev2g_controller_t *controller,
    ev2g_rt_snapshot_t *snapshot_bus,
    const ev2g_push_sink_t *push_sink,
    SemaphoreHandle_t lock
);

#endif /* EV2G_TELEMETRY_TASK_H */
