#ifndef EV2G_HTTP_H
#define EV2G_HTTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ev2g_relays.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EV2G_CONTENT_TEXT = 0,
    EV2G_CONTENT_JSON = 1,
    EV2G_CONTENT_HTML_INDEX = 2,
} ev2g_content_kind_t;

typedef struct {
    uint16_t status_code;
    ev2g_content_kind_t content_kind;
    size_t body_len;
} ev2g_http_response_t;

/**
 * Route an HTTP method + path against the EV2G controller.
 *
 * When content_kind == EV2G_CONTENT_HTML_INDEX, the caller serves the embedded
 * web/index.html asset directly and body_buf is unused.
 *
 * Supported routes:
 *   GET  /                    -> Embedded HTML UI
 *   GET  /api/state           -> JSON snapshot of relays + battery telemetry
 *   POST /api/relay/grid      -> Toggle grid/charge relay, return JSON state
 *   POST /api/relay/house1    -> Toggle house 1 relay, return JSON state
 *   POST /api/relay/house2    -> Toggle house 2 relay, return JSON state
 *   POST /api/emergency-off   -> Turn all relays OFF, return JSON state
 *
 * Legacy GET routes preserved (with House 1 / House 2 swap bug fixed):
 *   GET  /0                   -> Toggle grid/charge relay ("1" or "0")
 *   GET  /1                   -> Battery percent text summary
 *   GET  /2                   -> Toggle house 1 relay ("1" or "0")
 *   GET  /3                   -> Toggle house 2 relay ("1" or "0")
 */
ev2g_status_t ev2g_http_handle_route(
    ev2g_controller_t *ctrl,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
);

/**
 * Same as ev2g_http_handle_route, tagging the caller's transport so the
 * transport arbiter locks or rejects cross-transport requests deterministically.
 */
ev2g_status_t ev2g_http_handle_route_for_transport(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
);

/**
 * Parse the request line of a raw HTTP request buffer safely (no out-of-bounds
 * reads on truncated inputs) and extract method and path as NUL-terminated
 * strings.
 */
ev2g_status_t ev2g_http_parse_request_line(
    const char *raw_req,
    size_t raw_len,
    char *method_out,
    size_t method_size,
    char *path_out,
    size_t path_size
);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_HTTP_H */
