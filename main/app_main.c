#include "ble_gatt.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp32_hal.h"
#include "ev2g_relays.h"
#include "ev2g_transport.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "http_server.h"
#include "nvs_flash.h"
#include "telemetry_task.h"
#include "wifi_ap.h"

static const char *TAG = "ev2g_main";

static ev2g_hal_t s_hal;
static ev2g_controller_t s_controller;
static ev2g_transport_manager_t s_transport;
static SemaphoreHandle_t s_ctrl_lock = NULL;

static ev2g_status_t transport_start_cb(void *ctx, ev2g_transport_id_t transport)
{
    (void)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        if (ev2g_wifi_ap_start(&s_controller, s_ctrl_lock) != ESP_OK) {
            return EV2G_ERR_HAL;
        }
        return (ev2g_http_server_start(&s_controller, s_ctrl_lock) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        return (ev2g_ble_gatt_start(&s_controller, s_ctrl_lock) == ESP_OK)
                   ? EV2G_OK
                   : EV2G_ERR_HAL;
    }
    return EV2G_ERR_INVALID_ARG;
}

static ev2g_status_t transport_stop_cb(void *ctx, ev2g_transport_id_t transport)
{
    (void)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        (void)ev2g_http_server_stop();
        return (ev2g_wifi_ap_stop() == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        return (ev2g_ble_gatt_stop() == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
    }
    return EV2G_ERR_INVALID_ARG;
}

static const ev2g_transport_hal_t s_transport_hal = {
    .ctx = NULL,
    .start = transport_start_cb,
    .stop = transport_stop_cb,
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

    ev2g_controller_attach_transport(&s_controller, &s_transport);
    if (ev2g_transport_init(&s_transport, &s_transport_hal, &s_controller.events) != EV2G_OK) {
        ESP_LOGE(TAG, "Failed to start Wi-Fi + BLE selection layer");
        return;
    }

    ESP_ERROR_CHECK(ev2g_telemetry_task_start(&s_controller, s_ctrl_lock));

    ESP_LOGI(TAG, "EV2G ready in SELECTING mode: connect via Wi-Fi (%s) or BLE (%s) to lock protocol",
             CONFIG_EV2G_WIFI_SSID, CONFIG_EV2G_BLE_DEVICE_NAME);
}
