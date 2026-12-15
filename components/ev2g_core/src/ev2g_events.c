#include "ev2g_events.h"

#include <string.h>

void ev2g_event_log_init(ev2g_event_log_t *log)
{
    if (log == NULL) {
        return;
    }
    memset(log, 0, sizeof(*log));
    log->next_seq = 1U;
}

void ev2g_event_log_push(ev2g_event_log_t *log, ev2g_event_type_t type, uint32_t code, uint32_t value)
{
    if (log == NULL) {
        return;
    }
    ev2g_event_t *slot = &log->entries[log->write_idx];
    slot->seq = log->next_seq++;
    slot->type = type;
    slot->code = code;
    slot->value = value;

    log->write_idx = (log->write_idx + 1U) % EV2G_EVENT_RING_CAPACITY;
    if (log->count < EV2G_EVENT_RING_CAPACITY) {
        log->count++;
    }
}

size_t ev2g_event_log_count(const ev2g_event_log_t *log)
{
    return (log != NULL) ? log->count : 0U;
}

const ev2g_event_t *ev2g_event_log_get_oldest(const ev2g_event_log_t *log, size_t offset)
{
    if (log == NULL || offset >= log->count) {
        return NULL;
    }
    size_t start = (log->count == EV2G_EVENT_RING_CAPACITY) ? log->write_idx : 0U;
    size_t idx = (start + offset) % EV2G_EVENT_RING_CAPACITY;
    return &log->entries[idx];
}

const char *ev2g_event_type_name(ev2g_event_type_t type)
{
    switch (type) {
        case EV2G_EVT_BOOT_SAFE:
            return "BOOT_SAFE";
        case EV2G_EVT_RELAY_CHANGED:
            return "RELAY_CHANGED";
        case EV2G_EVT_MODE_CHANGED:
            return "MODE_CHANGED";
        case EV2G_EVT_EMERGENCY_OFF:
            return "EMERGENCY_OFF";
        case EV2G_EVT_HAL_FAULT:
            return "HAL_FAULT";
        case EV2G_EVT_INTERLOCK_BLOCKED:
            return "INTERLOCK_BLOCKED";
        case EV2G_EVT_TRANSPORT_SELECTING:
            return "TRANSPORT_SELECTING";
        case EV2G_EVT_TRANSPORT_LOCKED:
            return "TRANSPORT_LOCKED";
        case EV2G_EVT_TRANSPORT_REJECTED:
            return "TRANSPORT_REJECTED";
        default:
            return "NONE";
    }
}
