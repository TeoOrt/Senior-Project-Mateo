#ifndef EV2G_PROTOCOL_H
#define EV2G_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#include "ev2g_relays.h"
#include "ev2g_transport.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Upward streaming sink injected by the top-level firmware or host test fake.
 * Pushes encoded JSON telemetry frames to whichever transport is active
 * (Wi-Fi WebSocket broadcast or Bluetooth BLE GATT notifications).
 */
typedef struct {
    void *ctx;
    ev2g_status_t (*publish)(
        void *ctx,
        ev2g_transport_id_t transport,
        const char *frame,
        size_t len
    );
} ev2g_push_sink_t;

/**
 * Process a wire command arriving over ANY transport (Wi-Fi WebSocket OR
 * Bluetooth BLE GATT).
 *
 * Enforces transport lock-in, executes relay/controller logic, and writes a
 * NUL-terminated JSON response frame into resp_buf.
 *
 * Supported commands (case-insensitive, surrounding whitespace trimmed):
 *   STATE        -> {"type":"state",...}
 *   EVENTS       -> {"type":"events","events":[...]}
 *   GRID         -> Toggle Grid/Charge relay -> {"type":"state",...}
 *   HOUSE1       -> Toggle House 1 relay     -> {"type":"state",...}
 *   HOUSE2       -> Toggle House 2 relay     -> {"type":"state",...}
 *   STOP         -> Emergency all-off        -> {"type":"state",...}
 *   CLEAR_FAULT  -> Clear latched fault      -> {"type":"state",...}
 */
ev2g_status_t ev2g_protocol_handle_message(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *msg_raw,
    size_t msg_len,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
);

/**
 * Encode a live upward telemetry frame ({"type":"telemetry","seq":...}).
 */
ev2g_status_t ev2g_protocol_encode_telemetry(
    const ev2g_controller_t *ctrl,
    uint32_t seq,
    char *frame_buf,
    size_t frame_buf_size,
    size_t *out_frame_len
);

/**
 * Encode and push a live telemetry frame upward to the currently active/locked
 * transport via `sink`. During SELECTING, publishes to both transports so
 * whichever client connects sees immediate live data.
 */
ev2g_status_t ev2g_protocol_publish_telemetry(
    const ev2g_controller_t *ctrl,
    const ev2g_push_sink_t *sink,
    uint32_t seq
);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_PROTOCOL_H */
