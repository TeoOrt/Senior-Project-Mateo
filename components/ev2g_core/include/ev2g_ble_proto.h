#ifndef EV2G_BLE_PROTO_H
#define EV2G_BLE_PROTO_H

#include <stddef.h>
#include <stdint.h>

#include "ev2g_relays.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Handle an ASCII command received over the BLE GATT command characteristic.
 *
 * Automatically claims/enforces the BLE transport lock when a transport manager
 * is attached to the controller. Delegates execution to the same core command
 * layer as HTTP so relay state, safety interlocks, and JSON responses stay
 * 100% identical across Wi-Fi and Bluetooth.
 *
 * Supported commands (case-insensitive, surrounding whitespace ignored):
 *   STATE        -> JSON state snapshot
 *   EVENTS       -> JSON event log
 *   GRID         -> Toggle Grid/Charge relay
 *   HOUSE1       -> Toggle House 1 relay
 *   HOUSE2       -> Toggle House 2 relay
 *   STOP         -> All relays OFF (emergency stop)
 *   CLEAR_FAULT  -> Clear latched FAULT_SAFE_OFF
 */
ev2g_status_t ev2g_ble_handle_command(
    ev2g_controller_t *ctrl,
    const char *cmd_raw,
    size_t cmd_len,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_BLE_PROTO_H */
