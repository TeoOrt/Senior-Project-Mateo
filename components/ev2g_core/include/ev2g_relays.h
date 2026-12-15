#ifndef EV2G_RELAYS_H
#define EV2G_RELAYS_H

#include <stdbool.h>

#include "ev2g_events.h"
#include "ev2g_hal.h"
#include "ev2g_telemetry.h"
#include "ev2g_transport.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const ev2g_hal_t *hal;
    bool relay_state[EV2G_RELAY_COUNT];
    ev2g_telemetry_t telemetry;
    ev2g_event_log_t events;
    ev2g_transport_manager_t *transport;
    bool initialized;
} ev2g_controller_t;

/**
 * Attach a transport arbiter (Wi-Fi / BLE selection and lock-in) to the
 * controller.
 */
void ev2g_controller_attach_transport(
    ev2g_controller_t *ctrl,
    ev2g_transport_manager_t *transport
);

/**
 * Initialize the relay controller, telemetry filter, and event log, and drive
 * every relay and status LED to a safe OFF state.
 */
ev2g_status_t ev2g_controller_init(ev2g_controller_t *ctrl, const ev2g_hal_t *hal);

/**
 * Explicitly set a relay ON or OFF. Enforces safety interlocks:
 * - In FAULT_SAFE_OFF, turning ANY relay ON returns EV2G_ERR_SAFETY_INTERLOCK.
 * - In LOW_BATTERY_SHED, turning House 1 or House 2 ON returns
 *   EV2G_ERR_SAFETY_INTERLOCK (Grid/Charge remains allowed to recharge).
 */
ev2g_status_t ev2g_controller_set_relay(
    ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool active
);

/**
 * Toggle a relay and optionally return its new state.
 */
ev2g_status_t ev2g_controller_toggle_relay(
    ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool *out_new_state
);

/**
 * Read the last confirmed software state of a relay.
 */
ev2g_status_t ev2g_controller_get_relay(
    const ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool *out_state
);

/**
 * Emergency safe shutdown: drive all relays and the status LED OFF.
 */
ev2g_status_t ev2g_controller_all_off(ev2g_controller_t *ctrl);

/**
 * Sample the battery ADC via HAL, update the moving-average filter and
 * hysteresis FSM, and automatically shed loads or enter FAULT_SAFE_OFF.
 */
ev2g_status_t ev2g_controller_poll_telemetry(ev2g_controller_t *ctrl);

/**
 * Clear a latched FAULT_SAFE_OFF mode after operator acknowledgement.
 */
ev2g_status_t ev2g_controller_clear_fault(ev2g_controller_t *ctrl);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_RELAYS_H */
