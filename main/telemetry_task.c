#include "telemetry_task.h"

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/task.h"

static const char *TAG = "ev2g_telemetry";

#define EV2G_TELEMETRY_PERIOD_MS  250U
#define EV2G_TELEMETRY_STACK_SIZE 4096U
#define EV2G_TELEMETRY_PRIORITY   4U

typedef struct {
    ev2g_controller_t *controller;
    const ev2g_push_sink_t *push_sink;
    SemaphoreHandle_t lock;
} telemetry_task_ctx_t;

static telemetry_task_ctx_t s_task_ctx = {0};

static void telemetry_supervisor_loop(void *arg)
{
    telemetry_task_ctx_t *ctx = (telemetry_task_ctx_t *)arg;
    uint32_t seq = 0U;

    esp_err_t wdt_err = esp_task_wdt_add(NULL);
    if (wdt_err != ESP_OK) {
        ESP_LOGW(TAG, "Task watchdog add returned %d", (int)wdt_err);
    }

    while (1) {
        if (xSemaphoreTake(ctx->lock, pdMS_TO_TICKS(100)) == pdTRUE) {
            (void)ev2g_controller_poll_telemetry(ctx->controller);
            if (ctx->push_sink != NULL) {
                seq++;
                (void)ev2g_protocol_publish_telemetry(ctx->controller, ctx->push_sink, seq);
            }
            xSemaphoreGive(ctx->lock);
        }

        if (wdt_err == ESP_OK) {
            (void)esp_task_wdt_reset();
        }
        vTaskDelay(pdMS_TO_TICKS(EV2G_TELEMETRY_PERIOD_MS));
    }
}

esp_err_t ev2g_telemetry_task_start(
    ev2g_controller_t *controller,
    const ev2g_push_sink_t *push_sink,
    SemaphoreHandle_t lock
)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    s_task_ctx.controller = controller;
    s_task_ctx.push_sink = push_sink;
    s_task_ctx.lock = lock;

    BaseType_t ok = xTaskCreate(
        telemetry_supervisor_loop,
        "ev2g_telemetry",
        EV2G_TELEMETRY_STACK_SIZE,
        &s_task_ctx,
        EV2G_TELEMETRY_PRIORITY,
        NULL
    );
    return (ok == pdPASS) ? ESP_OK : ESP_ERR_NO_MEM;
}
