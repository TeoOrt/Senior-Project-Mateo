#include "ev2g_rt_snapshot.h"

#include <string.h>

#define EV2G_RT_SNAP_LOCK_WAIT_MS 100U

ev2g_rt_status_t ev2g_rt_snapshot_init(ev2g_rt_snapshot_t *snap, const ev2g_rt_os_t *os)
{
    if (snap == NULL || os == NULL || os->mutex_create == NULL ||
        os->mutex_lock == NULL || os->mutex_unlock == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    memset(snap, 0, sizeof(*snap));
    snap->os = os;
    snap->lock = os->mutex_create();
    if (snap->lock == NULL) {
        return EV2G_RT_ERR_OS;
    }
    return EV2G_RT_OK;
}

void ev2g_rt_snapshot_deinit(ev2g_rt_snapshot_t *snap)
{
    if (snap == NULL || snap->os == NULL) {
        return;
    }
    if (snap->lock != NULL && snap->os->mutex_destroy != NULL) {
        snap->os->mutex_destroy(snap->lock);
    }
    memset(snap, 0, sizeof(*snap));
}

ev2g_rt_status_t ev2g_rt_snapshot_publish(
    ev2g_rt_snapshot_t *snap,
    const char *frame,
    size_t len,
    uint32_t *out_seq
)
{
    if (snap == NULL || snap->os == NULL || snap->lock == NULL ||
        frame == NULL || len == 0U || len >= EV2G_RT_SNAPSHOT_MAX_BYTES) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    if (!snap->os->mutex_lock(snap->lock, EV2G_RT_SNAP_LOCK_WAIT_MS)) {
        return EV2G_RT_ERR_TIMEOUT;
    }

    memcpy(snap->data, frame, len);
    snap->data[len] = '\0';
    snap->len = len;
    snap->seq++;
    snap->publish_count++;
    uint32_t seq = snap->seq;

    snap->os->mutex_unlock(snap->lock);

    if (out_seq != NULL) {
        *out_seq = seq;
    }
    return EV2G_RT_OK;
}

ev2g_rt_status_t ev2g_rt_snapshot_read_latest(
    ev2g_rt_snapshot_t *snap,
    uint32_t *in_out_last_seq,
    char *out_buf,
    size_t out_buf_size,
    size_t *out_len
)
{
    if (snap == NULL || snap->os == NULL || snap->lock == NULL ||
        in_out_last_seq == NULL || out_buf == NULL || out_len == NULL || out_buf_size == 0U) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    if (!snap->os->mutex_lock(snap->lock, EV2G_RT_SNAP_LOCK_WAIT_MS)) {
        return EV2G_RT_ERR_TIMEOUT;
    }

    ev2g_rt_status_t st = EV2G_RT_ERR_NO_DATA;
    if (snap->seq != 0U && snap->seq != *in_out_last_seq) {
        if (snap->len + 1U > out_buf_size) {
            st = EV2G_RT_ERR_INVALID_ARG;
        } else {
            memcpy(out_buf, snap->data, snap->len + 1U);
            *out_len = snap->len;
            *in_out_last_seq = snap->seq;
            st = EV2G_RT_OK;
        }
    }

    snap->os->mutex_unlock(snap->lock);
    return st;
}
