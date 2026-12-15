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

ev2g_status_t ev2g_http_handle_route(
    ev2g_controller_t *ctrl,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
);

ev2g_status_t ev2g_http_handle_route_for_transport(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
);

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
