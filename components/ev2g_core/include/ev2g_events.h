#ifndef EV2G_EVENTS_H
#define EV2G_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EV2G_EVENT_RING_CAPACITY 16U

typedef enum {
    EV2G_EVT_NONE = 0,
    EV2G_EVT_BOOT_SAFE = 1,
    EV2G_EVT_RELAY_CHANGED = 2,
    EV2G_EVT_MODE_CHANGED = 3,
    EV2G_EVT_EMERGENCY_OFF = 4,
    EV2G_EVT_HAL_FAULT = 5,
    EV2G_EVT_INTERLOCK_BLOCKED = 6,
    EV2G_EVT_TRANSPORT_SELECTING = 7,
    EV2G_EVT_TRANSPORT_LOCKED = 8,
    EV2G_EVT_TRANSPORT_REJECTED = 9,
} ev2g_event_type_t;

typedef struct {
    uint32_t seq;
    ev2g_event_type_t type;
    uint32_t code;
    uint32_t value;
} ev2g_event_t;

/**
 * Fixed-size ring buffer (zero dynamic allocation) storing recent controller
 * events for diagnostics, host tests, and the embedded web UI.
 */
typedef struct {
    ev2g_event_t entries[EV2G_EVENT_RING_CAPACITY];
    size_t write_idx;
    size_t count;
    uint32_t next_seq;
} ev2g_event_log_t;

void ev2g_event_log_init(ev2g_event_log_t *log);
void ev2g_event_log_push(ev2g_event_log_t *log, ev2g_event_type_t type, uint32_t code, uint32_t value);
size_t ev2g_event_log_count(const ev2g_event_log_t *log);
const ev2g_event_t *ev2g_event_log_get_oldest(const ev2g_event_log_t *log, size_t offset);
const char *ev2g_event_type_name(ev2g_event_type_t type);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_EVENTS_H */
