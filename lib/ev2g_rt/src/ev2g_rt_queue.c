#include "ev2g_rt_queue.h"

#include <string.h>

#define EV2G_RT_LOCK_WAIT_MS 100U

ev2g_rt_status_t ev2g_rt_queue_init(
    ev2g_rt_queue_t *q,
    const ev2g_rt_os_t *os,
    ev2g_rt_overflow_policy_t policy
)
{
    if (q == NULL || os == NULL || os->mutex_create == NULL ||
        os->mutex_lock == NULL || os->mutex_unlock == NULL ||
        os->sem_create == NULL || os->sem_take == NULL || os->sem_give == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    memset(q, 0, sizeof(*q));
    q->os = os;
    q->policy = policy;
    q->lock = os->mutex_create();
    if (q->lock == NULL) {
        return EV2G_RT_ERR_OS;
    }
    q->items_sem = os->sem_create(EV2G_RT_QUEUE_CAPACITY, 0U);
    if (q->items_sem == NULL) {
        if (os->mutex_destroy != NULL) {
            os->mutex_destroy(q->lock);
        }
        q->lock = NULL;
        return EV2G_RT_ERR_OS;
    }
    return EV2G_RT_OK;
}

void ev2g_rt_queue_deinit(ev2g_rt_queue_t *q)
{
    if (q == NULL || q->os == NULL) {
        return;
    }
    if (q->items_sem != NULL && q->os->sem_destroy != NULL) {
        q->os->sem_destroy(q->items_sem);
    }
    if (q->lock != NULL && q->os->mutex_destroy != NULL) {
        q->os->mutex_destroy(q->lock);
    }
    memset(q, 0, sizeof(*q));
}

ev2g_rt_status_t ev2g_rt_queue_push(ev2g_rt_queue_t *q, const ev2g_rt_msg_t *msg)
{
    if (q == NULL || q->os == NULL || q->lock == NULL || msg == NULL ||
        msg->payload_len > EV2G_RT_MSG_PAYLOAD_MAX) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    if (!q->os->mutex_lock(q->lock, EV2G_RT_LOCK_WAIT_MS)) {
        return EV2G_RT_ERR_TIMEOUT;
    }

    bool signal_sem = false;
    ev2g_rt_status_t st = EV2G_RT_OK;

    if (q->count >= EV2G_RT_QUEUE_CAPACITY) {
        if (q->policy == EV2G_RT_OVERFLOW_REJECT) {
            q->dropped_count++;
            st = EV2G_RT_ERR_QUEUE_FULL;
        } else {
            /* Drop oldest slot to keep bounded memory and fresh state */
            q->head = (q->head + 1U) % EV2G_RT_QUEUE_CAPACITY;
            q->count--;
            q->dropped_count++;
            q->slots[q->tail] = *msg;
            q->tail = (q->tail + 1U) % EV2G_RT_QUEUE_CAPACITY;
            q->count++;
        }
    } else {
        q->slots[q->tail] = *msg;
        q->tail = (q->tail + 1U) % EV2G_RT_QUEUE_CAPACITY;
        q->count++;
        if (q->count > q->high_water_mark) {
            q->high_water_mark = q->count;
        }
        signal_sem = true;
    }

    q->os->mutex_unlock(q->lock);

    if (signal_sem) {
        q->os->sem_give(q->items_sem);
    }
    return st;
}

ev2g_rt_status_t ev2g_rt_queue_pop(
    ev2g_rt_queue_t *q,
    ev2g_rt_msg_t *out_msg,
    uint32_t timeout_ms
)
{
    if (q == NULL || q->os == NULL || q->lock == NULL || out_msg == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    if (!q->os->sem_take(q->items_sem, timeout_ms)) {
        return EV2G_RT_ERR_QUEUE_EMPTY;
    }

    if (!q->os->mutex_lock(q->lock, EV2G_RT_LOCK_WAIT_MS)) {
        return EV2G_RT_ERR_TIMEOUT;
    }

    ev2g_rt_status_t st = EV2G_RT_ERR_QUEUE_EMPTY;
    if (q->count > 0U) {
        *out_msg = q->slots[q->head];
        q->head = (q->head + 1U) % EV2G_RT_QUEUE_CAPACITY;
        q->count--;
        st = EV2G_RT_OK;
    }

    q->os->mutex_unlock(q->lock);
    return st;
}

size_t ev2g_rt_queue_depth(ev2g_rt_queue_t *q)
{
    if (q == NULL || q->os == NULL || q->lock == NULL) {
        return 0U;
    }
    if (!q->os->mutex_lock(q->lock, EV2G_RT_LOCK_WAIT_MS)) {
        return 0U;
    }
    size_t depth = q->count;
    q->os->mutex_unlock(q->lock);
    return depth;
}

uint32_t ev2g_rt_queue_dropped(ev2g_rt_queue_t *q)
{
    if (q == NULL || q->os == NULL || q->lock == NULL) {
        return 0U;
    }
    if (!q->os->mutex_lock(q->lock, EV2G_RT_LOCK_WAIT_MS)) {
        return 0U;
    }
    uint32_t dropped = q->dropped_count;
    q->os->mutex_unlock(q->lock);
    return dropped;
}
