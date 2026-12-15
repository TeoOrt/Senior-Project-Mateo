#ifndef EV2G_RT_SNAPSHOT_H
#define EV2G_RT_SNAPSHOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ev2g_rt_os.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EV2G_RT_SNAPSHOT_MAX_BYTES 512U

/**
 * Latest-Wins Telemetry Snapshot Bus (zero dynamic allocation).
 *
 * Producers publish immutable frames at fixed cadence (e.g. 250 ms).
 * Any number of consumers (WebSocket broadcaster, BLE notify, upstream edge
 * relay) read the latest sequence without building unbounded per-client queues.
 * Slow consumers automatically skip stale intermediate frames instead of
 * exhausting ESP32 RAM.
 */
typedef struct {
    const ev2g_rt_os_t *os;
    ev2g_rt_mutex_t lock;
    char data[EV2G_RT_SNAPSHOT_MAX_BYTES];
    size_t len;
    uint32_t seq;
    uint32_t publish_count;
} ev2g_rt_snapshot_t;

ev2g_rt_status_t ev2g_rt_snapshot_init(ev2g_rt_snapshot_t *snap, const ev2g_rt_os_t *os);
void ev2g_rt_snapshot_deinit(ev2g_rt_snapshot_t *snap);

ev2g_rt_status_t ev2g_rt_snapshot_publish(
    ev2g_rt_snapshot_t *snap,
    const char *frame,
    size_t len,
    uint32_t *out_seq
);

/**
 * Copy the latest snapshot if its sequence is newer than *last_seen_seq.
 * Returns EV2G_RT_ERR_NO_DATA when no newer snapshot exists.
 */
ev2g_rt_status_t ev2g_rt_snapshot_read_latest(
    ev2g_rt_snapshot_t *snap,
    uint32_t *in_out_last_seq,
    char *out_buf,
    size_t out_buf_size,
    size_t *out_len
);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_RT_SNAPSHOT_H */
