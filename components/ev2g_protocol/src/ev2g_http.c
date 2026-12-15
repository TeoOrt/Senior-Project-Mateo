#include "ev2g_http.h"

#include <stdio.h>
#include <string.h>

#include "ev2g_battery.h"
#include "ev2g_protocol.h"

static ev2g_status_t write_text_response(
    uint16_t status_code,
    ev2g_content_kind_t kind,
    const char *text,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
)
{
    size_t len = strlen(text);
    if (len + 1U > body_buf_size) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(body_buf, text, len + 1U);
    out_resp->status_code = status_code;
    out_resp->content_kind = kind;
    out_resp->body_len = len;
    return EV2G_OK;
}

static ev2g_status_t dispatch_via_protocol(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *cmd,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
)
{
    size_t out_len = 0U;
    ev2g_status_t st = ev2g_protocol_handle_message(
        ctrl,
        transport,
        cmd,
        strlen(cmd),
        body_buf,
        body_buf_size,
        &out_len
    );

    out_resp->content_kind = EV2G_CONTENT_JSON;
    out_resp->body_len = out_len;
    if (st == EV2G_OK) {
        out_resp->status_code = 200U;
        return EV2G_OK;
    }
    if (st == EV2G_ERR_TRANSPORT_LOCKED) {
        out_resp->status_code = 403U;
        return EV2G_OK;
    }
    if (st == EV2G_ERR_SAFETY_INTERLOCK) {
        out_resp->status_code = 409U;
        return EV2G_OK;
    }
    if (st == EV2G_ERR_BUFFER_TOO_SMALL) {
        return st;
    }
    out_resp->status_code = 500U;
    return EV2G_OK;
}

ev2g_status_t ev2g_http_parse_request_line(
    const char *raw_req,
    size_t raw_len,
    char *method_out,
    size_t method_size,
    char *path_out,
    size_t path_size
)
{
    if (raw_req == NULL || method_out == NULL || path_out == NULL ||
        method_size < 2U || path_size < 2U || raw_len == 0U) {
        return EV2G_ERR_INVALID_ARG;
    }

    size_t idx = 0U;
    size_t m_len = 0U;
    while (idx < raw_len && raw_req[idx] != ' ' && raw_req[idx] != '\r' && raw_req[idx] != '\n') {
        if (m_len + 1U >= method_size) {
            return EV2G_ERR_BUFFER_TOO_SMALL;
        }
        method_out[m_len++] = raw_req[idx++];
    }
    if (m_len == 0U || idx >= raw_len || raw_req[idx] != ' ') {
        return EV2G_ERR_INVALID_ARG;
    }
    method_out[m_len] = '\0';
    idx++;

    size_t p_len = 0U;
    while (idx < raw_len && raw_req[idx] != ' ' && raw_req[idx] != '?' &&
           raw_req[idx] != '\r' && raw_req[idx] != '\n') {
        if (p_len + 1U >= path_size) {
            return EV2G_ERR_BUFFER_TOO_SMALL;
        }
        path_out[p_len++] = raw_req[idx++];
    }
    if (p_len == 0U || path_out[0] != '/') {
        return EV2G_ERR_INVALID_ARG;
    }
    path_out[p_len] = '\0';
    return EV2G_OK;
}

ev2g_status_t ev2g_http_handle_route(
    ev2g_controller_t *ctrl,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
)
{
    return ev2g_http_handle_route_for_transport(
        ctrl,
        EV2G_TRANSPORT_WIFI,
        method,
        path,
        body_buf,
        body_buf_size,
        out_resp
    );
}

ev2g_status_t ev2g_http_handle_route_for_transport(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *method,
    const char *path,
    char *body_buf,
    size_t body_buf_size,
    ev2g_http_response_t *out_resp
)
{
    if (ctrl == NULL || !ctrl->initialized || method == NULL || path == NULL ||
        body_buf == NULL || body_buf_size == 0U || out_resp == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    if (ctrl->transport != NULL) {
        ev2g_status_t tr_st = ev2g_transport_claim(ctrl->transport, transport);
        if (tr_st == EV2G_ERR_TRANSPORT_LOCKED) {
            return write_text_response(
                403U,
                EV2G_CONTENT_JSON,
                "{\"type\":\"error\",\"error\":\"transport_locked\"}",
                body_buf,
                body_buf_size,
                out_resp
            );
        }
    }

    bool is_get = (strcmp(method, "GET") == 0);
    bool is_post = (strcmp(method, "POST") == 0);

    if (is_get && strcmp(path, "/") == 0) {
        out_resp->status_code = 200U;
        out_resp->content_kind = EV2G_CONTENT_HTML_INDEX;
        out_resp->body_len = 0U;
        return EV2G_OK;
    }
    if (is_get && strcmp(path, "/api/state") == 0) {
        return dispatch_via_protocol(ctrl, transport, "STATE", body_buf, body_buf_size, out_resp);
    }
    if (is_get && strcmp(path, "/api/events") == 0) {
        return dispatch_via_protocol(ctrl, transport, "EVENTS", body_buf, body_buf_size, out_resp);
    }
    if (is_post && strcmp(path, "/api/relay/grid") == 0) {
        return dispatch_via_protocol(ctrl, transport, "GRID", body_buf, body_buf_size, out_resp);
    }
    if (is_post && strcmp(path, "/api/relay/house1") == 0) {
        return dispatch_via_protocol(ctrl, transport, "HOUSE1", body_buf, body_buf_size, out_resp);
    }
    if (is_post && strcmp(path, "/api/relay/house2") == 0) {
        return dispatch_via_protocol(ctrl, transport, "HOUSE2", body_buf, body_buf_size, out_resp);
    }
    if (is_post && strcmp(path, "/api/emergency-off") == 0) {
        return dispatch_via_protocol(ctrl, transport, "STOP", body_buf, body_buf_size, out_resp);
    }
    if (is_post && strcmp(path, "/api/clear-fault") == 0) {
        return dispatch_via_protocol(ctrl, transport, "CLEAR_FAULT", body_buf, body_buf_size, out_resp);
    }

    /* Backward-compatible legacy routes */
    if (is_get && strcmp(path, "/0") == 0) {
        bool active = false;
        ev2g_status_t st = ev2g_controller_toggle_relay(ctrl, EV2G_RELAY_GRID_CHARGE, &active);
        if (st == EV2G_ERR_SAFETY_INTERLOCK) {
            return write_text_response(409U, EV2G_CONTENT_TEXT, "INTERLOCK", body_buf, body_buf_size, out_resp);
        }
        return (st == EV2G_OK)
                   ? write_text_response(200U, EV2G_CONTENT_TEXT, active ? "1" : "0", body_buf, body_buf_size, out_resp)
                   : write_text_response(500U, EV2G_CONTENT_TEXT, "ERR", body_buf, body_buf_size, out_resp);
    }

    if (is_get && strcmp(path, "/1") == 0) {
        ev2g_battery_reading_t bat;
        if (ev2g_battery_read(ctrl->hal, &bat) != EV2G_OK) {
            return write_text_response(500U, EV2G_CONTENT_TEXT, "ADC Error", body_buf, body_buf_size, out_resp);
        }
        int written = bat.low_power
                          ? snprintf(body_buf, body_buf_size, "Battery: %u%% (%lu mV) - Low Power Charge Now",
                                     (unsigned int)bat.percent, (unsigned long)bat.millivolts)
                          : snprintf(body_buf, body_buf_size, "Battery: %u%% (%lu mV)",
                                     (unsigned int)bat.percent, (unsigned long)bat.millivolts);
        if (written < 0 || (size_t)written >= body_buf_size) {
            return EV2G_ERR_BUFFER_TOO_SMALL;
        }
        out_resp->status_code = 200U;
        out_resp->content_kind = EV2G_CONTENT_TEXT;
        out_resp->body_len = (size_t)written;
        return EV2G_OK;
    }

    if (is_get && strcmp(path, "/2") == 0) {
        bool active = false;
        ev2g_status_t st = ev2g_controller_toggle_relay(ctrl, EV2G_RELAY_HOUSE_1, &active);
        if (st == EV2G_ERR_SAFETY_INTERLOCK) {
            return write_text_response(409U, EV2G_CONTENT_TEXT, "INTERLOCK", body_buf, body_buf_size, out_resp);
        }
        return (st == EV2G_OK)
                   ? write_text_response(200U, EV2G_CONTENT_TEXT, active ? "1" : "0", body_buf, body_buf_size, out_resp)
                   : write_text_response(500U, EV2G_CONTENT_TEXT, "ERR", body_buf, body_buf_size, out_resp);
    }

    if (is_get && strcmp(path, "/3") == 0) {
        bool active = false;
        ev2g_status_t st = ev2g_controller_toggle_relay(ctrl, EV2G_RELAY_HOUSE_2, &active);
        if (st == EV2G_ERR_SAFETY_INTERLOCK) {
            return write_text_response(409U, EV2G_CONTENT_TEXT, "INTERLOCK", body_buf, body_buf_size, out_resp);
        }
        return (st == EV2G_OK)
                   ? write_text_response(200U, EV2G_CONTENT_TEXT, active ? "1" : "0", body_buf, body_buf_size, out_resp)
                   : write_text_response(500U, EV2G_CONTENT_TEXT, "ERR", body_buf, body_buf_size, out_resp);
    }

    return write_text_response(404U, EV2G_CONTENT_TEXT, "Not Found", body_buf, body_buf_size, out_resp);
}
