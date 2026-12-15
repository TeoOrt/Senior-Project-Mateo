#ifndef EV2G_RT_ACTOR_H
#define EV2G_RT_ACTOR_H

#include <stdbool.h>
#include <stdint.h>

#include "ev2g_rt_os.h"
#include "ev2g_rt_queue.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ev2g_rt_actor_handler_t)(void *state_ctx, const ev2g_rt_msg_t *msg);
typedef void (*ev2g_rt_actor_tick_t)(void *state_ctx);

/**
 * Single-Owner Active Object (Actor).
 *
 * Guarantees that ALL mutations to `state_ctx` happen on exactly ONE thread.
 * Multiple network producers (Wi-Fi WS, BLE GATT, timers) enqueue commands via
 * ev2g_rt_actor_post() without touching shared state or taking nested locks.
 */
typedef struct {
    const ev2g_rt_os_t *os;
    ev2g_rt_queue_t inbox;
    ev2g_rt_actor_handler_t on_msg;
    ev2g_rt_actor_tick_t on_tick;
    void *state_ctx;
    uint32_t tick_ms;
    bool running;
    uint32_t processed_count;
} ev2g_rt_actor_t;

ev2g_rt_status_t ev2g_rt_actor_init(
    ev2g_rt_actor_t *actor,
    const ev2g_rt_os_t *os,
    ev2g_rt_overflow_policy_t policy,
    ev2g_rt_actor_handler_t on_msg,
    ev2g_rt_actor_tick_t on_tick,
    void *state_ctx,
    uint32_t tick_ms
);

/**
 * Spawn the single dedicated owner task for this actor.
 */
ev2g_rt_status_t ev2g_rt_actor_start(
    ev2g_rt_actor_t *actor,
    const char *task_name,
    uint32_t stack_bytes,
    uint32_t priority
);

/**
 * Enqueue a message from any producer task (non-blocking, bounded backpressure).
 */
ev2g_rt_status_t ev2g_rt_actor_post(ev2g_rt_actor_t *actor, const ev2g_rt_msg_t *msg);

/**
 * Execute one deterministic step of the actor loop (used by both the FreeRTOS
 * task and single-threaded host unit tests!).
 */
ev2g_rt_status_t ev2g_rt_actor_step(ev2g_rt_actor_t *actor, uint32_t wait_ms);

void ev2g_rt_actor_stop(ev2g_rt_actor_t *actor);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_RT_ACTOR_H */
