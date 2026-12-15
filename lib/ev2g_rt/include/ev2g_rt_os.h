#ifndef EV2G_RT_OS_H
#define EV2G_RT_OS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EV2G_RT_OK = 0,
    EV2G_RT_ERR_INVALID_ARG = -1,
    EV2G_RT_ERR_QUEUE_FULL = -2,
    EV2G_RT_ERR_QUEUE_EMPTY = -3,
    EV2G_RT_ERR_TIMEOUT = -4,
    EV2G_RT_ERR_OS = -5,
    EV2G_RT_ERR_NO_DATA = -6,
} ev2g_rt_status_t;

typedef void *ev2g_rt_mutex_t;
typedef void *ev2g_rt_sem_t;
typedef void (*ev2g_rt_task_fn_t)(void *arg);

/**
 * OS primitives port injected into lib/ev2g_rt.
 *
 * Production firmware uses ev2g_rt_os_freertos() (lib/ev2g_rt/src/ev2g_rt_os_freertos.c).
 * Host unit/stress tests use a deterministic fake OS (test/fake_rt_os.c).
 */
typedef struct {
    ev2g_rt_mutex_t (*mutex_create)(void);
    void (*mutex_destroy)(ev2g_rt_mutex_t mtx);
    bool (*mutex_lock)(ev2g_rt_mutex_t mtx, uint32_t timeout_ms);
    void (*mutex_unlock)(ev2g_rt_mutex_t mtx);

    ev2g_rt_sem_t (*sem_create)(uint32_t max_count, uint32_t initial_count);
    void (*sem_destroy)(ev2g_rt_sem_t sem);
    bool (*sem_take)(ev2g_rt_sem_t sem, uint32_t timeout_ms);
    void (*sem_give)(ev2g_rt_sem_t sem);

    ev2g_rt_status_t (*task_spawn)(
        const char *name,
        ev2g_rt_task_fn_t fn,
        void *arg,
        uint32_t stack_bytes,
        uint32_t priority
    );
    void (*delay_ms)(uint32_t ms);
} ev2g_rt_os_t;

/**
 * Provided by ev2g_rt_os_freertos.c on ESP32 builds.
 */
const ev2g_rt_os_t *ev2g_rt_os_freertos(void);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_RT_OS_H */
