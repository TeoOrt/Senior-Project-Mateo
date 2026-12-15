#include "esp_err.h"
#include "esp_log.h"
#include "esp32_hal.h"
#include "ev2g_relays.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "http_server.h"
#include "nvs_flash.h"
#include "telemetry_task.h"
#include "wifi_ap.h"

static const char *TAG = "ev2g_main";

static ev2g_hal_t s_hal;
static ev2g_controller_t s_controller;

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

    SemaphoreHandle_t ctrl_lock = xSemaphoreCreateMutex();
    if (ctrl_lock == NULL) {
        ESP_LOGE(TAG, "Failed to create controller mutex");
        return;
    }

    ESP_ERROR_CHECK(ev2g_wifi_ap_start());
    ESP_ERROR_CHECK(ev2g_telemetry_task_start(&s_controller, ctrl_lock));
    ESP_ERROR_CHECK(ev2g_http_server_start(&s_controller, ctrl_lock));

    ESP_LOGI(TAG, "EP Electric EV2G controller ready (telemetry + watchdog active)");
}
