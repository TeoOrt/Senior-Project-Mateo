#include "ev2g_transport.h"

#include <stddef.h>

static bool is_valid_transport(ev2g_transport_id_t id)
{
    return (id == EV2G_TRANSPORT_WIFI) || (id == EV2G_TRANSPORT_BLE);
}

static ev2g_transport_id_t other_transport(ev2g_transport_id_t id)
{
    return (id == EV2G_TRANSPORT_WIFI) ? EV2G_TRANSPORT_BLE : EV2G_TRANSPORT_WIFI;
}

ev2g_status_t ev2g_transport_init(
    ev2g_transport_manager_t *mgr,
    const ev2g_transport_hal_t *hal,
    ev2g_event_log_t *events
)
{
    if (mgr == NULL || hal == NULL || hal->start == NULL || hal->stop == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    mgr->hal = hal;
    mgr->events = events;
    mgr->state = EV2G_TRANSPORT_UNINITIALIZED;
    mgr->active = EV2G_TRANSPORT_NONE;

    ev2g_status_t st = hal->start(hal->ctx, EV2G_TRANSPORT_WIFI);
    if (st != EV2G_OK) {
        return st;
    }

    st = hal->start(hal->ctx, EV2G_TRANSPORT_BLE);
    if (st != EV2G_OK) {
        (void)hal->stop(hal->ctx, EV2G_TRANSPORT_WIFI);
        return st;
    }

    mgr->state = EV2G_TRANSPORT_SELECTING;
    if (mgr->events != NULL) {
        ev2g_event_log_push(mgr->events, EV2G_EVT_TRANSPORT_SELECTING, 0U, 0U);
    }
    return EV2G_OK;
}

ev2g_status_t ev2g_transport_claim(
    ev2g_transport_manager_t *mgr,
    ev2g_transport_id_t transport
)
{
    if (mgr == NULL || !is_valid_transport(transport) ||
        mgr->state == EV2G_TRANSPORT_UNINITIALIZED) {
        return EV2G_ERR_INVALID_ARG;
    }

    if (mgr->state == EV2G_TRANSPORT_LOCKED) {
        if (mgr->active == transport) {
            return EV2G_OK;
        }
        if (mgr->events != NULL) {
            ev2g_event_log_push(
                mgr->events,
                EV2G_EVT_TRANSPORT_REJECTED,
                (uint32_t)transport,
                (uint32_t)mgr->active
            );
        }
        return EV2G_ERR_TRANSPORT_LOCKED;
    }

    /* First transport to connect wins and locks the controller until reboot */
    mgr->active = transport;
    mgr->state = EV2G_TRANSPORT_LOCKED;

    ev2g_transport_id_t unused = other_transport(transport);
    ev2g_status_t stop_st = mgr->hal->stop(mgr->hal->ctx, unused);
    if (mgr->events != NULL) {
        ev2g_event_log_push(
            mgr->events,
            EV2G_EVT_TRANSPORT_LOCKED,
            (uint32_t)transport,
            (stop_st == EV2G_OK) ? 1U : 0U
        );
    }
    return EV2G_OK;
}

bool ev2g_transport_is_allowed(
    const ev2g_transport_manager_t *mgr,
    ev2g_transport_id_t transport
)
{
    if (mgr == NULL || !is_valid_transport(transport)) {
        return false;
    }
    if (mgr->state == EV2G_TRANSPORT_SELECTING) {
        return true;
    }
    return (mgr->state == EV2G_TRANSPORT_LOCKED) && (mgr->active == transport);
}

const char *ev2g_transport_id_name(ev2g_transport_id_t id)
{
    switch (id) {
        case EV2G_TRANSPORT_WIFI:
            return "WIFI";
        case EV2G_TRANSPORT_BLE:
            return "BLE";
        default:
            return "NONE";
    }
}

const char *ev2g_transport_state_name(ev2g_transport_state_t state)
{
    switch (state) {
        case EV2G_TRANSPORT_SELECTING:
            return "SELECTING";
        case EV2G_TRANSPORT_LOCKED:
            return "LOCKED";
        default:
            return "UNINITIALIZED";
    }
}
