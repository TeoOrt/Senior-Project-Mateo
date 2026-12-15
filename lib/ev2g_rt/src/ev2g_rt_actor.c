#include "ev2g_rt_actor.h"

#include <string.h>

static void actor_task_entry(void *arg)
{
    ev2g_rt_actor_t *actor = (ev2g_rt_actor_t *)arg;
    while (actor->running) {
        (void)ev2g_rt_actor_step(actor, actor->tick_ms);
    }
}

ev2g_rt_status_t ev2g_rt_actor_init(
    ev2g_rt_actor_t *actor,
    const ev2g_rt_os_t *os,
    ev2g_rt_overflow_policy_t policy,
    ev2g_rt_actor_handler_t on_msg,
    ev2g_rt_actor_tick_t on_tick,
    void *state_ctx,
    uint32_t tick_ms
)
{
    if (actor == NULL || os == NULL || on_msg == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    memset(actor, 0, sizeof(*actor));
    ev2g_rt_status_t st = ev2g_rt_queue_init(&actor->inbox, os, policy);
    if (st != EV2G_RT_OK) {
        return st;
    }

    actor->os = os;
    actor->on_msg = on_msg;
    actor->on_tick = on_tick;
    actor->state_ctx = state_ctx;
    actor->tick_ms = (tick_ms > 0U) ? tick_ms : 100U;
    actor->running = false;
    return EV2G_RT_OK;
}

ev2g_rt_status_t ev2g_rt_actor_start(
    ev2g_rt_actor_t *actor,
    const char *task_name,
    uint32_t stack_bytes,
    uint32_t priority
)
{
    if (actor == NULL || actor->os == NULL || actor->os->task_spawn == NULL || task_name == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    actor->running = true;
    ev2g_rt_status_t st = actor->os->task_spawn(
        task_name,
        actor_task_entry,
        actor,
        stack_bytes,
        priority
    );
    if (st != EV2G_RT_OK) {
        actor->running = false;
    }
    return st;
}

ev2g_rt_status_t ev2g_rt_actor_post(ev2g_rt_actor_t *actor, const ev2g_rt_msg_t *msg)
{
    if (actor == NULL || msg == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }
    return ev2g_rt_queue_push(&actor->inbox, msg);
}

ev2g_rt_status_t ev2g_rt_actor_step(ev2g_rt_actor_t *actor, uint32_t wait_ms)
{
    if (actor == NULL) {
        return EV2G_RT_ERR_INVALID_ARG;
    }

    ev2g_rt_msg_t msg;
    ev2g_rt_status_t st = ev2g_rt_queue_pop(&actor->inbox, &msg, wait_ms);
    if (st == EV2G_RT_OK) {
        actor->on_msg(actor->state_ctx, &msg);
        actor->processed_count++;
        return EV2G_RT_OK;
    }

    if (st == EV2G_RT_ERR_QUEUE_EMPTY && actor->on_tick != NULL) {
        actor->on_tick(actor->state_ctx);
        return EV2G_RT_OK;
    }

    return st;
}

void ev2g_rt_actor_stop(ev2g_rt_actor_t *actor)
{
    if (actor != NULL) {
        actor->running = false;
    }
}
