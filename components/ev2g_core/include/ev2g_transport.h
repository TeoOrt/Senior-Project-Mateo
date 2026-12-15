#ifndef EV2G_TRANSPORT_H
#define EV2G_TRANSPORT_H

#include <stdbool.h>

#include "ev2g_events.h"
#include "ev2g_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EV2G_TRANSPORT_NONE = 0,
    EV2G_TRANSPORT_WIFI = 1,
    EV2G_TRANSPORT_BLE = 2,
} ev2g_transport_id_t;

typedef enum {
    EV2G_TRANSPORT_UNINITIALIZED = 0,
    EV2G_TRANSPORT_SELECTING = 1,
    EV2G_TRANSPORT_LOCKED = 2,
} ev2g_transport_state_t;

/**
 * Transport Hardware Abstraction Layer (HAL) for radio lifecycle management.
 *
 * Production firmware supplies Wi-Fi SoftAP + NimBLE BLE start/stop callbacks.
 * Host unit tests supply a fake transport HAL to verify lock-in and unused
 * radio shutdown without physical silicon.
 */
typedef struct {
    void *ctx;
    ev2g_status_t (*start)(void *ctx, ev2g_transport_id_t transport);
    ev2g_status_t (*stop)(void *ctx, ev2g_transport_id_t transport);
} ev2g_transport_hal_t;

typedef struct {
    const ev2g_transport_hal_t *hal;
    ev2g_event_log_t *events;
    ev2g_transport_state_t state;
    ev2g_transport_id_t active;
} ev2g_transport_manager_t;

/**
 * Start all available communication transports (Wi-Fi + BLE) and enter
 * EV2G_TRANSPORT_SELECTING mode.
 */
ev2g_status_t ev2g_transport_init(
    ev2g_transport_manager_t *mgr,
    const ev2g_transport_hal_t *hal,
    ev2g_event_log_t *events
);

/**
 * Notify the arbiter that a client connected or sent a command on `transport`.
 *
 * - If SELECTING: locks to `transport` until reboot and shuts down the other
 *   radio via `hal->stop` to save RAM and eliminate 2.4 GHz RF contention.
 * - If LOCKED on the same transport: returns EV2G_OK.
 * - If LOCKED on a different transport: rejects with EV2G_ERR_TRANSPORT_LOCKED.
 */
ev2g_status_t ev2g_transport_claim(
    ev2g_transport_manager_t *mgr,
    ev2g_transport_id_t transport
);

/**
 * Check whether commands arriving over `transport` are currently permitted.
 */
bool ev2g_transport_is_allowed(
    const ev2g_transport_manager_t *mgr,
    ev2g_transport_id_t transport
);

const char *ev2g_transport_id_name(ev2g_transport_id_t id);
const char *ev2g_transport_state_name(ev2g_transport_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_TRANSPORT_H */
