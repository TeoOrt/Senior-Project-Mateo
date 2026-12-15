#include "esp_err.h"
#include "esp_log.h"
#include "esp32_hal.h"
#include "ev2g_ble_transport.h"
#include "ev2g_protocol.h"
#include "ev2g_relays.h"
#include "ev2g_rt_os.h"
#include "ev2g_rt_snapshot.h"
#include "ev2g_transport.h"
#include "ev2g_wifi_transport.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"
#include "telemetry_task.h"

static const char *TAG = "ev2g_main";

static ev2g_hal_t s_hal;
static ev2g_controller_t s_controller;
static ev2g_transport_manager_t s_transport;
static ev2g_rt_snapshot_t s_snapshot_bus;
static SemaphoreHandle_t s_ctrl_lock = NULL;

static ev2g_status_t transport_start_cb(void *ctx, ev2g_transport_id_t transport)
{
    (void)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        return (ev2g_wifi_transport_start(&s_controller, s_ctrl_lock) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        return (ev2g_ble_transport_start(&s_controller, s_ctrl_lock) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    return EV2G_ERR_INVALID_ARG;
}

static ev2g_status_t transport_stop_cb(void *ctx, ev2g_transport_id_t transport)
{
    (void)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        return (ev2g_wifi_transport_stop() == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        return (ev2g_ble_transport_stop() == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
    }
    return EV2G_ERR_INVALID_ARG;
}

static ev2g_status_t upward_publish_cb(
    void *ctx,
    ev2g_transport_id_t transport,
    const char *frame,
    size_t len
)
{
    (void)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        return (ev2g_wifi_transport_broadcast(frame, len) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        return (ev2g_ble_transport_notify(frame, len) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    return EV2G_ERR_INVALID_ARG;
}

static const ev2g_transport_hal_t s_transport_hal = {
    .ctx = NULL,
    .start = transport_start_cb,
    .stop = transport_stop_cb,
};

static const ev2g_push_sink_t s_push_sink = {
    .ctx = NULL,
    .publish = upward_publish_cb,
};

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

void app_main(void)
{
    ESP_ERROR_CHECK(init_nvs());
    ESP_ERROR_CHECK(esp32_hal_init(&s_hal));

    if (ev2g_controller_init(&s_controller, &s_hal) != EV2G_OK) {
        ESP_LOGE(TAG, "Failed to initialize EV2G controller into safe OFF state");
        return;
    }

    s_ctrl_lock = xSemaphoreCreateMutex();
    if (s_ctrl_lock == NULL) {
        ESP_LOGE(TAG, "Failed to create controller mutex");
        return;
    }

    if (ev2g_rt_snapshot_init(&s_snapshot_bus, ev2g_rt_os_freertos()) != EV2G_RT_OK) {
        ESP_LOGE(TAG, "Failed to initialize latest-wins telemetry snapshot bus");
        return;
    }

    ev2g_controller_attach_transport(&s_controller, &s_transport);
    if (ev2g_transport_init(&s_transport, &s_transport_hal, &s_controller.events) != EV2G_OK) {
        ESP_LOGE(TAG, "Failed to start Wi-Fi WebSocket + BLE selection layer");
        return;
    }

    ESP_ERROR_CHECK(ev2g_telemetry_task_start(&s_controller, &s_snapshot_bus, &s_push_sink, s_ctrl_lock));

    ESP_LOGI(TAG, "EV2G ready in SELECTING mode: Wi-Fi WS (%s) or BLE (%s) with live upward telemetry",
             CONFIG_EV2G_WIFI_SSID, CONFIG_EV2G_BLE_DEVICE_NAME);
}
