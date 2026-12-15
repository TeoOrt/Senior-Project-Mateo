#include "fake_rt_os.h"

#include <stdlib.h>

typedef struct {
    bool locked;
} fake_mutex_t;

typedef struct {
    uint32_t count;
    uint32_t max_count;
} fake_sem_t;

static ev2g_rt_mutex_t fake_mutex_create(void)
{
    fake_mutex_t *m = (fake_mutex_t *)calloc(1U, sizeof(fake_mutex_t));
    return (ev2g_rt_mutex_t)m;
}

static void fake_mutex_destroy(ev2g_rt_mutex_t mtx)
{
    free(mtx);
}

static bool fake_mutex_lock(ev2g_rt_mutex_t mtx, uint32_t timeout_ms)
{
    (void)timeout_ms;
    fake_mutex_t *m = (fake_mutex_t *)mtx;
    if (m == NULL || m->locked) {
        return false;
    }
    m->locked = true;
    return true;
}

static void fake_mutex_unlock(ev2g_rt_mutex_t mtx)
{
    fake_mutex_t *m = (fake_mutex_t *)mtx;
    if (m != NULL) {
        m->locked = false;
    }
}

static ev2g_rt_sem_t fake_sem_create(uint32_t max_count, uint32_t initial_count)
{
    fake_sem_t *s = (fake_sem_t *)calloc(1U, sizeof(fake_sem_t));
    if (s == NULL) {
        return NULL;
    }
    s->max_count = max_count;
    s->count = (initial_count <= max_count) ? initial_count : max_count;
    return (ev2g_rt_sem_t)s;
}

static void fake_sem_destroy(ev2g_rt_sem_t sem)
{
    free(sem);
}

static bool fake_sem_take(ev2g_rt_sem_t sem, uint32_t timeout_ms)
{
    (void)timeout_ms;
    fake_sem_t *s = (fake_sem_t *)sem;
    if (s == NULL || s->count == 0U) {
        return false;
    }
    s->count--;
    return true;
}

static void fake_sem_give(ev2g_rt_sem_t sem)
{
    fake_sem_t *s = (fake_sem_t *)sem;
    if (s != NULL && s->count < s->max_count) {
        s->count++;
    }
}

static ev2g_rt_status_t fake_task_spawn(
    const char *name,
    ev2g_rt_task_fn_t fn,
    void *arg,
    uint32_t stack_bytes,
    uint32_t priority
)
{
    (void)name;
    (void)fn;
    (void)arg;
    (void)stack_bytes;
    (void)priority;
    return EV2G_RT_OK;
}

static void fake_delay_ms(uint32_t ms)
{
    (void)ms;
}

static const ev2g_rt_os_t s_fake_os = {
    .mutex_create = fake_mutex_create,
    .mutex_destroy = fake_mutex_destroy,
    .mutex_lock = fake_mutex_lock,
    .mutex_unlock = fake_mutex_unlock,
    .sem_create = fake_sem_create,
    .sem_destroy = fake_sem_destroy,
    .sem_take = fake_sem_take,
    .sem_give = fake_sem_give,
    .task_spawn = fake_task_spawn,
    .delay_ms = fake_delay_ms,
};

const ev2g_rt_os_t *ev2g_fake_rt_os(void)
{
    return &s_fake_os;
}
