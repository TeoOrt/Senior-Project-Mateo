#include "ev2g_rt_os.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static ev2g_rt_mutex_t fr_mutex_create(void)
{
    return (ev2g_rt_mutex_t)xSemaphoreCreateMutex();
}

static void fr_mutex_destroy(ev2g_rt_mutex_t mtx)
{
    if (mtx != NULL) {
        vSemaphoreDelete((SemaphoreHandle_t)mtx);
    }
}

static bool fr_mutex_lock(ev2g_rt_mutex_t mtx, uint32_t timeout_ms)
{
    if (mtx == NULL) {
        return false;
    }
    return (xSemaphoreTake((SemaphoreHandle_t)mtx, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
}

static void fr_mutex_unlock(ev2g_rt_mutex_t mtx)
{
    if (mtx != NULL) {
        (void)xSemaphoreGive((SemaphoreHandle_t)mtx);
    }
}

static ev2g_rt_sem_t fr_sem_create(uint32_t max_count, uint32_t initial_count)
{
    return (ev2g_rt_sem_t)xSemaphoreCreateCounting(max_count, initial_count);
}

static void fr_sem_destroy(ev2g_rt_sem_t sem)
{
    if (sem != NULL) {
        vSemaphoreDelete((SemaphoreHandle_t)sem);
    }
}

static bool fr_sem_take(ev2g_rt_sem_t sem, uint32_t timeout_ms)
{
    if (sem == NULL) {
        return false;
    }
    return (xSemaphoreTake((SemaphoreHandle_t)sem, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
}

static void fr_sem_give(ev2g_rt_sem_t sem)
{
    if (sem != NULL) {
        (void)xSemaphoreGive((SemaphoreHandle_t)sem);
    }
}

static ev2g_rt_status_t fr_task_spawn(
    const char *name,
    ev2g_rt_task_fn_t fn,
    void *arg,
    uint32_t stack_bytes,
    uint32_t priority
)
{
    BaseType_t ok = xTaskCreate(
        fn,
        name,
        stack_bytes,
        arg,
        (UBaseType_t)priority,
        NULL
    );
    return (ok == pdPASS) ? EV2G_RT_OK : EV2G_RT_ERR_OS;
}

static void fr_delay_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static const ev2g_rt_os_t s_freertos_os = {
    .mutex_create = fr_mutex_create,
    .mutex_destroy = fr_mutex_destroy,
    .mutex_lock = fr_mutex_lock,
    .mutex_unlock = fr_mutex_unlock,
    .sem_create = fr_sem_create,
    .sem_destroy = fr_sem_destroy,
    .sem_take = fr_sem_take,
    .sem_give = fr_sem_give,
    .task_spawn = fr_task_spawn,
    .delay_ms = fr_delay_ms,
};

const ev2g_rt_os_t *ev2g_rt_os_freertos(void)
{
    return &s_freertos_os;
}
