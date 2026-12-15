#include "ev2g_relays.h"

#include <stddef.h>

#include "ev2g_battery.h"

static bool is_valid_relay(ev2g_relay_id_t relay)
{
    return (relay >= EV2G_RELAY_GRID_CHARGE) && (relay < EV2G_RELAY_COUNT);
}

static bool is_house_load_relay(ev2g_relay_id_t relay)
{
    return (relay == EV2G_RELAY_HOUSE_1) || (relay == EV2G_RELAY_HOUSE_2);
}

static ev2g_status_t apply_relay_raw(ev2g_controller_t *ctrl, ev2g_relay_id_t relay, bool active)
{
    ev2g_status_t st = ctrl->hal->set_relay_pin(ctrl->hal->ctx, relay, active);
    if (st != EV2G_OK) {
        ev2g_event_log_push(&ctrl->events, EV2G_EVT_HAL_FAULT, (uint32_t)relay, active ? 1U : 0U);
        return st;
    }

    if (relay == EV2G_RELAY_GRID_CHARGE && ctrl->hal->set_status_led != NULL) {
        ev2g_status_t led_st = ctrl->hal->set_status_led(ctrl->hal->ctx, active);
        if (led_st != EV2G_OK) {
            return led_st;
        }
    }

    if (ctrl->relay_state[(int)relay] != active) {
        ctrl->relay_state[(int)relay] = active;
        ev2g_event_log_push(&ctrl->events, EV2G_EVT_RELAY_CHANGED, (uint32_t)relay, active ? 1U : 0U);
    }
    return EV2G_OK;
}

ev2g_status_t ev2g_controller_init(ev2g_controller_t *ctrl, const ev2g_hal_t *hal)
{
    if (ctrl == NULL || hal == NULL || hal->set_relay_pin == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    ctrl->hal = hal;
    ctrl->transport = NULL;
    ctrl->initialized = false;
    ev2g_telemetry_init(&ctrl->telemetry);
    ev2g_event_log_init(&ctrl->events);

    for (int i = 0; i < (int)EV2G_RELAY_COUNT; ++i) {
        ev2g_relay_id_t relay = (ev2g_relay_id_t)i;
        ctrl->relay_state[i] = false;
        ev2g_status_t st = hal->set_relay_pin(hal->ctx, relay, false);
        if (st != EV2G_OK) {
            return st;
        }
    }

    if (hal->set_status_led != NULL) {
        ev2g_status_t st = hal->set_status_led(hal->ctx, false);
        if (st != EV2G_OK) {
            return st;
        }
    }

    ctrl->initialized = true;
    ev2g_event_log_push(&ctrl->events, EV2G_EVT_BOOT_SAFE, 0U, 0U);
    return EV2G_OK;
}

ev2g_status_t ev2g_controller_set_relay(
    ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool active
)
{
    if (ctrl == NULL || !ctrl->initialized || !is_valid_relay(relay)) {
        return EV2G_ERR_INVALID_ARG;
    }

    if (active) {
        if (ctrl->telemetry.mode == EV2G_SYS_FAULT_SAFE_OFF) {
            ev2g_event_log_push(&ctrl->events, EV2G_EVT_INTERLOCK_BLOCKED, (uint32_t)relay, (uint32_t)ctrl->telemetry.mode);
            return EV2G_ERR_SAFETY_INTERLOCK;
        }
        if (ctrl->telemetry.mode == EV2G_SYS_LOW_BATTERY_SHED && is_house_load_relay(relay)) {
            ev2g_event_log_push(&ctrl->events, EV2G_EVT_INTERLOCK_BLOCKED, (uint32_t)relay, (uint32_t)ctrl->telemetry.mode);
            return EV2G_ERR_SAFETY_INTERLOCK;
        }
    }

    return apply_relay_raw(ctrl, relay, active);
}

ev2g_status_t ev2g_controller_toggle_relay(
    ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool *out_new_state
)
{
    if (ctrl == NULL || !ctrl->initialized || !is_valid_relay(relay)) {
        return EV2G_ERR_INVALID_ARG;
    }

    bool next_state = !ctrl->relay_state[(int)relay];
    ev2g_status_t st = ev2g_controller_set_relay(ctrl, relay, next_state);
    if (st != EV2G_OK) {
        return st;
    }

    if (out_new_state != NULL) {
        *out_new_state = next_state;
    }
    return EV2G_OK;
}

ev2g_status_t ev2g_controller_get_relay(
    const ev2g_controller_t *ctrl,
    ev2g_relay_id_t relay,
    bool *out_state
)
{
    if (ctrl == NULL || !ctrl->initialized || !is_valid_relay(relay) || out_state == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    *out_state = ctrl->relay_state[(int)relay];
    return EV2G_OK;
}

ev2g_status_t ev2g_controller_all_off(ev2g_controller_t *ctrl)
{
    if (ctrl == NULL || !ctrl->initialized) {
        return EV2G_ERR_INVALID_ARG;
    }

    ev2g_status_t first_err = EV2G_OK;
    for (int i = 0; i < (int)EV2G_RELAY_COUNT; ++i) {
        ev2g_status_t st = apply_relay_raw(ctrl, (ev2g_relay_id_t)i, false);
        if (st != EV2G_OK && first_err == EV2G_OK) {
            first_err = st;
        }
    }
    ev2g_event_log_push(&ctrl->events, EV2G_EVT_EMERGENCY_OFF, 0U, 0U);
    return first_err;
}

ev2g_status_t ev2g_controller_poll_telemetry(ev2g_controller_t *ctrl)
{
    if (ctrl == NULL || !ctrl->initialized) {
        return EV2G_ERR_INVALID_ARG;
    }

    ev2g_battery_reading_t reading;
    ev2g_status_t st = ev2g_battery_read(ctrl->hal, &reading);
    if (st != EV2G_OK) {
        ev2g_event_log_push(&ctrl->events, EV2G_EVT_HAL_FAULT, (uint32_t)EV2G_ADC_BATTERY, 0U);
        bool changed = ev2g_telemetry_record_fault(&ctrl->telemetry);
        if (changed) {
            ev2g_event_log_push(&ctrl->events, EV2G_EVT_MODE_CHANGED, (uint32_t)ctrl->telemetry.mode, 0U);
        }
        if (ctrl->telemetry.mode == EV2G_SYS_FAULT_SAFE_OFF) {
            (void)ev2g_controller_all_off(ctrl);
        }
        return st;
    }

    bool changed = ev2g_telemetry_push_mv(&ctrl->telemetry, reading.millivolts);
    if (changed) {
        ev2g_event_log_push(&ctrl->events, EV2G_EVT_MODE_CHANGED, (uint32_t)ctrl->telemetry.mode, ctrl->telemetry.filtered_mv);
        if (ctrl->telemetry.mode == EV2G_SYS_LOW_BATTERY_SHED) {
            (void)apply_relay_raw(ctrl, EV2G_RELAY_HOUSE_1, false);
            (void)apply_relay_raw(ctrl, EV2G_RELAY_HOUSE_2, false);
        }
    }
    return EV2G_OK;
}

ev2g_status_t ev2g_controller_clear_fault(ev2g_controller_t *ctrl)
{
    if (ctrl == NULL || !ctrl->initialized) {
        return EV2G_ERR_INVALID_ARG;
    }
    ev2g_system_mode_t prev = ctrl->telemetry.mode;
    ev2g_telemetry_reset_fault(&ctrl->telemetry);
    if (ctrl->telemetry.mode != prev) {
        ev2g_event_log_push(&ctrl->events, EV2G_EVT_MODE_CHANGED, (uint32_t)ctrl->telemetry.mode, ctrl->telemetry.filtered_mv);
    }
    return EV2G_OK;
}

void ev2g_controller_attach_transport(
    ev2g_controller_t *ctrl,
    ev2g_transport_manager_t *transport
)
{
    if (ctrl != NULL) {
        ctrl->transport = transport;
    }
}
