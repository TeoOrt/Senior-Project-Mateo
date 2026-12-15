#ifndef EV2G_RT_QUEUE_H
#define EV2G_RT_QUEUE_H

#include <stddef.h>
#include <stdint.h>

#include "ev2g_rt_os.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EV2G_RT_QUEUE_CAPACITY 32U
#define EV2G_RT_MSG_PAYLOAD_MAX 96U

typedef enum {
    EV2G_RT_OVERFLOW_REJECT = 0,      /* Backpressure: return QUEUE_FULL to caller */
    EV2G_RT_OVERFLOW_DROP_OLDEST = 1, /* Telemetry/status: evict stalest item */
} ev2g_rt_overflow_policy_t;

typedef struct {
    uint32_t msg_type;
    uint32_t source_id;
    size_t payload_len;
    char payload[EV2G_RT_MSG_PAYLOAD_MAX];
    void *reply_ctx;
} ev2g_rt_msg_t;

typedef struct {
    const ev2g_rt_os_t *os;
    ev2g_rt_mutex_t lock;
    ev2g_rt_sem_t items_sem;
    ev2g_rt_overflow_policy_t policy;
    ev2g_rt_msg_t slots[EV2G_RT_QUEUE_CAPACITY];
    size_t head;
    size_t tail;
    size_t count;
    size_t high_water_mark;
    uint32_t dropped_count;
} ev2g_rt_queue_t;

ev2g_rt_status_t ev2g_rt_queue_init(
    ev2g_rt_queue_t *q,
    const ev2g_rt_os_t *os,
    ev2g_rt_overflow_policy_t policy
);

void ev2g_rt_queue_deinit(ev2g_rt_queue_t *q);

/**
 * Non-blocking MPSC push with explicit backpressure or drop-oldest policy.
 * Never allocates heap memory and never blocks a network RX callback.
 */
ev2g_rt_status_t ev2g_rt_queue_push(ev2g_rt_queue_t *q, const ev2g_rt_msg_t *msg);

/**
 * Pop next message, waiting up to timeout_ms when the queue is empty.
 */
ev2g_rt_status_t ev2g_rt_queue_pop(
    ev2g_rt_queue_t *q,
    ev2g_rt_msg_t *out_msg,
    uint32_t timeout_ms
);

size_t ev2g_rt_queue_depth(ev2g_rt_queue_t *q);
uint32_t ev2g_rt_queue_dropped(ev2g_rt_queue_t *q);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_RT_QUEUE_H */
