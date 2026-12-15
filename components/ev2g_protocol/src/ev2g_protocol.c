#include "ev2g_protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "ev2g_battery.h"
#include "ev2g_events.h"
#include "ev2g_telemetry.h"

static ev2g_status_t write_error_frame(
    const char *code,
    char *buf,
    size_t buf_size,
    size_t *out_len
)
{
    int n = snprintf(buf, buf_size, "{\"type\":\"error\",\"error\":\"%s\"}", code);
    if (n < 0 || (size_t)n >= buf_size) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = (size_t)n;
    return EV2G_OK;
}

static ev2g_status_t encode_snapshot_frame(
    const ev2g_controller_t *ctrl,
    const char *frame_type,
    bool include_seq,
    uint32_t seq,
    char *buf,
    size_t buf_size,
    size_t *out_len
)
{
    ev2g_battery_reading_t bat;
    ev2g_status_t st = ev2g_battery_read(ctrl->hal, &bat);
    if (st != EV2G_OK) {
        (void)write_error_frame("adc_read_failed", buf, buf_size, out_len);
        return st;
    }

    uint32_t filtered_mv = (ctrl->telemetry.sample_count > 0U)
                               ? ctrl->telemetry.filtered_mv
                               : bat.millivolts;
    const char *tr_state = (ctrl->transport != NULL)
                               ? ev2g_transport_state_name(ctrl->transport->state)
                               : "UNMANAGED";
    const char *tr_active = (ctrl->transport != NULL)
                                ? ev2g_transport_id_name(ctrl->transport->active)
                                : "WIFI";

    int written = 0;
    if (include_seq) {
        written = snprintf(
            buf,
            buf_size,
            "{\"type\":\"%s\",\"seq\":%lu,\"mode\":\"%s\","
            "\"transport\":{\"state\":\"%s\",\"active\":\"%s\"},"
            "\"relays\":{\"gridCharge\":%s,\"house1\":%s,\"house2\":%s},"
            "\"battery\":{\"raw\":%u,\"millivolts\":%lu,\"filteredMillivolts\":%lu,\"percent\":%u,\"lowPower\":%s}}",
            frame_type,
            (unsigned long)seq,
            ev2g_system_mode_name(ctrl->telemetry.mode),
            tr_state,
            tr_active,
            ctrl->relay_state[EV2G_RELAY_GRID_CHARGE] ? "true" : "false",
            ctrl->relay_state[EV2G_RELAY_HOUSE_1] ? "true" : "false",
            ctrl->relay_state[EV2G_RELAY_HOUSE_2] ? "true" : "false",
            (unsigned int)bat.raw_adc,
            (unsigned long)bat.millivolts,
            (unsigned long)filtered_mv,
            (unsigned int)bat.percent,
            bat.low_power ? "true" : "false"
        );
    } else {
        written = snprintf(
            buf,
            buf_size,
            "{\"type\":\"%s\",\"mode\":\"%s\","
            "\"transport\":{\"state\":\"%s\",\"active\":\"%s\"},"
            "\"relays\":{\"gridCharge\":%s,\"house1\":%s,\"house2\":%s},"
            "\"battery\":{\"raw\":%u,\"millivolts\":%lu,\"filteredMillivolts\":%lu,\"percent\":%u,\"lowPower\":%s}}",
            frame_type,
            ev2g_system_mode_name(ctrl->telemetry.mode),
            tr_state,
            tr_active,
            ctrl->relay_state[EV2G_RELAY_GRID_CHARGE] ? "true" : "false",
            ctrl->relay_state[EV2G_RELAY_HOUSE_1] ? "true" : "false",
            ctrl->relay_state[EV2G_RELAY_HOUSE_2] ? "true" : "false",
            (unsigned int)bat.raw_adc,
            (unsigned long)bat.millivolts,
            (unsigned long)filtered_mv,
            (unsigned int)bat.percent,
            bat.low_power ? "true" : "false"
        );
    }

    if (written < 0 || (size_t)written >= buf_size) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }

    *out_len = (size_t)written;
    return EV2G_OK;
}

static ev2g_status_t encode_events_frame(
    const ev2g_controller_t *ctrl,
    char *buf,
    size_t buf_size,
    size_t *out_len
)
{
    size_t pos = 0U;
    int n = snprintf(buf, buf_size, "{\"type\":\"events\",\"events\":[");
    if (n < 0 || (size_t)n >= buf_size) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }
    pos = (size_t)n;

    size_t count = ev2g_event_log_count(&ctrl->events);
    for (size_t i = 0U; i < count; ++i) {
        const ev2g_event_t *evt = ev2g_event_log_get_oldest(&ctrl->events, i);
        n = snprintf(
            buf + pos,
            buf_size - pos,
            "%s{\"seq\":%lu,\"type\":\"%s\",\"code\":%lu,\"value\":%lu}",
            (i == 0U) ? "" : ",",
            (unsigned long)evt->seq,
            ev2g_event_type_name(evt->type),
            (unsigned long)evt->code,
            (unsigned long)evt->value
        );
        if (n < 0 || (size_t)n >= (buf_size - pos)) {
            return EV2G_ERR_BUFFER_TOO_SMALL;
        }
        pos += (size_t)n;
    }

    n = snprintf(buf + pos, buf_size - pos, "]}");
    if (n < 0 || (size_t)n >= (buf_size - pos)) {
        return EV2G_ERR_BUFFER_TOO_SMALL;
    }
    pos += (size_t)n;
    *out_len = pos;
    return EV2G_OK;
}

static ev2g_status_t toggle_relay_for_protocol(
    ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
)
{
    ev2g_status_t st = ev2g_controller_toggle_relay(ctrl, relay, NULL);
    if (st == EV2G_ERR_SAFETY_INTERLOCK) {
        (void)write_error_frame("safety_interlock_active", resp_buf, resp_buf_size, out_resp_len);
        return EV2G_ERR_SAFETY_INTERLOCK;
    }
    if (st != EV2G_OK) {
        (void)write_error_frame("hal_failed", resp_buf, resp_buf_size, out_resp_len);
        return st;
    }
    return encode_snapshot_frame(ctrl, "state", false, 0U, resp_buf, resp_buf_size, out_resp_len);
}

ev2g_status_t ev2g_protocol_handle_message(
    ev2g_controller_t *ctrl,
    ev2g_transport_id_t transport,
    const char *msg_raw,
    size_t msg_len,
    char *resp_buf,
    size_t resp_buf_size,
    size_t *out_resp_len
)
{
    if (ctrl == NULL || !ctrl->initialized || msg_raw == NULL ||
        resp_buf == NULL || resp_buf_size == 0U || out_resp_len == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    if (ctrl->transport != NULL) {
        ev2g_status_t tr_st = ev2g_transport_claim(ctrl->transport, transport);
        if (tr_st == EV2G_ERR_TRANSPORT_LOCKED) {
            (void)write_error_frame("transport_locked", resp_buf, resp_buf_size, out_resp_len);
            return EV2G_ERR_TRANSPORT_LOCKED;
        }
    }

    size_t start = 0U;
    while (start < msg_len && isspace((unsigned char)msg_raw[start])) {
        start++;
    }
    size_t end = msg_len;
    while (end > start && isspace((unsigned char)msg_raw[end - 1U])) {
        end--;
    }

    char cmd[32];
    size_t norm_len = end - start;
    if (norm_len == 0U || norm_len >= sizeof(cmd)) {
        (void)write_error_frame("unknown_command", resp_buf, resp_buf_size, out_resp_len);
        return EV2G_ERR_INVALID_ARG;
    }
    for (size_t i = 0U; i < norm_len; ++i) {
        cmd[i] = (char)toupper((unsigned char)msg_raw[start + i]);
    }
    cmd[norm_len] = '\0';

    if (strcmp(cmd, "STATE") == 0) {
        return encode_snapshot_frame(ctrl, "state", false, 0U, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "EVENTS") == 0) {
        return encode_events_frame(ctrl, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "GRID") == 0) {
        return toggle_relay_for_protocol(ctrl, EV2G_RELAY_GRID_CHARGE, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "HOUSE1") == 0) {
        return toggle_relay_for_protocol(ctrl, EV2G_RELAY_HOUSE_1, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "HOUSE2") == 0) {
        return toggle_relay_for_protocol(ctrl, EV2G_RELAY_HOUSE_2, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "STOP") == 0) {
        ev2g_status_t st = ev2g_controller_all_off(ctrl);
        if (st != EV2G_OK) {
            (void)write_error_frame("hal_failed", resp_buf, resp_buf_size, out_resp_len);
            return st;
        }
        return encode_snapshot_frame(ctrl, "state", false, 0U, resp_buf, resp_buf_size, out_resp_len);
    }
    if (strcmp(cmd, "CLEAR_FAULT") == 0) {
        (void)ev2g_controller_clear_fault(ctrl);
        return encode_snapshot_frame(ctrl, "state", false, 0U, resp_buf, resp_buf_size, out_resp_len);
    }

    (void)write_error_frame("unknown_command", resp_buf, resp_buf_size, out_resp_len);
    return EV2G_ERR_INVALID_ARG;
}

ev2g_status_t ev2g_protocol_encode_telemetry(
    const ev2g_controller_t *ctrl,
    uint32_t seq,
    char *frame_buf,
    size_t frame_buf_size,
    size_t *out_frame_len
)
{
    if (ctrl == NULL || !ctrl->initialized || frame_buf == NULL ||
        frame_buf_size == 0U || out_frame_len == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }
    return encode_snapshot_frame(ctrl, "telemetry", true, seq, frame_buf, frame_buf_size, out_frame_len);
}

ev2g_status_t ev2g_protocol_publish_telemetry(
    const ev2g_controller_t *ctrl,
    const ev2g_push_sink_t *sink,
    uint32_t seq
)
{
    if (ctrl == NULL || !ctrl->initialized || sink == NULL || sink->publish == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    char frame[384];
    size_t frame_len = 0U;
    ev2g_status_t st = ev2g_protocol_encode_telemetry(ctrl, seq, frame, sizeof(frame), &frame_len);
    if (st != EV2G_OK) {
        return st;
    }

    if (ctrl->transport != NULL && ctrl->transport->state == EV2G_TRANSPORT_LOCKED) {
        return sink->publish(sink->ctx, ctrl->transport->active, frame, frame_len);
    }

    ev2g_status_t wifi_st = sink->publish(sink->ctx, EV2G_TRANSPORT_WIFI, frame, frame_len);
    ev2g_status_t ble_st = sink->publish(sink->ctx, EV2G_TRANSPORT_BLE, frame, frame_len);
    return (wifi_st != EV2G_OK) ? wifi_st : ble_st;
}
