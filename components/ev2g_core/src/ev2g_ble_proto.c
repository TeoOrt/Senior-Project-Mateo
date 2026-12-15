#include "ev2g_ble_proto.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "ev2g_http.h"

static ev2g_status_t write_err_json(
    const char *err_code,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
)
{
    int n = snprintf(resp_buf, resp_buf_size, "{\"error\":\"%s\"}", err_code);
    if (n < 0 || (size_t)n >= resp_buf_size) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }
    *out_resp_len = (size_t)n;
    return EV2G_OK;
}

ev2g_status_t ev2g_ble_handle_command(
    ev2g_controller_t *ctrl,
    const char *cmd_raw,
    size_t cmd_len,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
)
{
    if (ctrl == NULL || !ctrl->initialized || cmd_raw == NULL ||
        resp_buf == NULL || resp_buf_size == 0U || out_resp_len == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    if (ctrl->transport != NULL) {
        ev2g_status_t claim_st = ev2g_transport_claim(ctrl->transport, EV2G_TRANSPORT_BLE);
        if (claim_st == EV2G_ERR_TRANSPORT_LOCKED) {
            (void)write_err_json("transport_locked_to_wifi", resp_buf, resp_buf_size, out_resp_len);
            return EV2G_ERR_TRANSPORT_LOCKED;
        }
    }

    /* Trim leading/trailing whitespace and normalize to uppercase */
    size_t start = 0U;
    while (start < cmd_len && isspace((unsigned char)cmd_raw[start])) {
        start++;
    }
    size_t end = cmd_len;
    while (end > start && isspace((unsigned char)cmd_raw[end - 1U])) {
        end--;
    }

    char cmd[32];
    size_t norm_len = end - start;
    if (norm_len == 0U || norm_len >= sizeof(cmd)) {
        (void)write_err_json("unknown_command", resp_buf, resp_buf_size, out_resp_len);
        return EV2G_ERR_INVALID_ARG;
    }
    for (size_t i = 0U; i < norm_len; ++i) {
        cmd[i] = (char)toupper((unsigned char)cmd_raw[start + i]);
    }
    cmd[norm_len] = '\0';

    const char *method = NULL;
    const char *path = NULL;
    if (strcmp(cmd, "STATE") == 0) {
        method = "GET";
        path = "/api/state";
    } else if (strcmp(cmd, "EVENTS") == 0) {
        method = "GET";
        path = "/api/events";
    } else if (strcmp(cmd, "GRID") == 0) {
        method = "POST";
        path = "/api/relay/grid";
    } else if (strcmp(cmd, "HOUSE1") == 0) {
        method = "POST";
        path = "/api/relay/house1";
    } else if (strcmp(cmd, "HOUSE2") == 0) {
        method = "POST";
        path = "/api/relay/house2";
    } else if (strcmp(cmd, "STOP") == 0) {
        method = "POST";
        path = "/api/emergency-off";
    } else if (strcmp(cmd, "CLEAR_FAULT") == 0) {
        method = "POST";
        path = "/api/clear-fault";
    } else {
        (void)write_err_json("unknown_command", resp_buf, resp_buf_size, out_resp_len);
        return EV2G_ERR_INVALID_ARG;
    }

    ev2g_http_response_t resp = {0};
    ev2g_status_t st = ev2g_http_handle_route_for_transport(
        ctrl,
        EV2G_TRANSPORT_BLE,
        method,
        path,
        resp_buf,
        resp_buf_size,
        &resp
    );
    if (st != EV2G_OK) {
        return st;
    }
    *out_resp_len = resp.body_len;
    if (resp.status_code == 409U) {
        return EV2G_ERR_SAFETY_INTERLOCK;
    }
    return EV2G_OK;
}
