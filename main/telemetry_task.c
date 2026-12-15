#include "telemetry_task.h"

#include <stdbool.h>

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "ev2g_rt_actor.h"
#include "ev2g_rt_os.h"

static const char *TAG = "ev2g_telemetry";

#define EV2G_TELEMETRY_PERIOD_MS  250U
#define EV2G_TELEMETRY_STACK_SIZE 4096U
#define EV2G_TELEMETRY_PRIORITY   4U

typedef struct {
    ev2g_controller_t *controller;
    ev2g_rt_snapshot_t *snapshot_bus;
    const ev2g_push_sink_t *push_sink;
    SemaphoreHandle_t lock;
    uint32_t seq;
    bool wdt_registered;
} telemetry_actor_ctx_t;

static telemetry_actor_ctx_t s_ctx = {0};
static ev2g_rt_actor_t s_actor;

static void on_telemetry_msg(void *state_ctx, const ev2g_rt_msg_t *msg)
{
    (void)state_ctx;
    (void)msg;
}

static void on_telemetry_tick(void *state_ctx)
{
    telemetry_actor_ctx_t *ctx = (telemetry_actor_ctx_t *)state_ctx;

    if (!ctx->wdt_registered) {
        if (esp_task_wdt_add(NULL) == ESP_OK) {
            ctx->wdt_registered = true;
        }
    }

    if (xSemaphoreTake(ctx->lock, pdMS_TO_TICKS(100)) == pdTRUE) {
        (void)ev2g_controller_poll_telemetry(ctx->controller);
        ctx->seq++;

        char frame[384];
        size_t frame_len = 0U;
        if (ev2g_protocol_encode_telemetry(ctx->controller, ctx->seq, frame, sizeof(frame), &frame_len) == EV2G_OK) {
            if (ctx->snapshot_bus != NULL) {
                (void)ev2g_rt_snapshot_publish(ctx->snapshot_bus, frame, frame_len, NULL);
            }
            if (ctx->push_sink != NULL) {
                (void)ev2g_protocol_publish_telemetry(ctx->controller, ctx->push_sink, ctx->seq);
            }
        }
        xSemaphoreGive(ctx->lock);
    }

    if (ctx->wdt_registered) {
        (void)esp_task_wdt_reset();
    }
}

esp_err_t ev2g_telemetry_task_start(
    ev2g_controller_t *controller,
    ev2g_rt_snapshot_t *snapshot_bus,
    const ev2g_push_sink_t *push_sink,
    SemaphoreHandle_t lock
)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    s_ctx.controller = controller;
    s_ctx.snapshot_bus = snapshot_bus;
    s_ctx.push_sink = push_sink;
    s_ctx.lock = lock;
    s_ctx.seq = 0U;
    s_ctx.wdt_registered = false;

    const ev2g_rt_os_t *os = ev2g_rt_os_freertos();
    if (ev2g_rt_actor_init(
            &s_actor,
            os,
            EV2G_RT_OVERFLOW_DROP_OLDEST,
            on_telemetry_msg,
            on_telemetry_tick,
            &s_ctx,
            EV2G_TELEMETRY_PERIOD_MS) != EV2G_RT_OK) {
        return ESP_FAIL;
    }

    if (ev2g_rt_actor_start(
            &s_actor,
            "ev2g_telemetry",
            EV2G_TELEMETRY_STACK_SIZE,
            EV2G_TELEMETRY_PRIORITY) != EV2G_RT_OK) {
        ESP_LOGE(TAG, "Failed to start telemetry actor");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
