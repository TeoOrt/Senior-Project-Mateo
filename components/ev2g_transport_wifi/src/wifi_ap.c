#include "ev2g_wifi_transport.h"

#include <stdbool.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "ev2g_transport.h"

/* Internal ws_server hooks within ev2g_transport_wifi */
esp_err_t ev2g_ws_server_start(ev2g_controller_t *controller, SemaphoreHandle_t lock);
esp_err_t ev2g_ws_server_stop(void);

static const char *TAG = "ev2g_wifi";

static ev2g_controller_t *s_controller = NULL;
static SemaphoreHandle_t s_lock = NULL;
static esp_event_handler_instance_t s_event_instance = NULL;
static bool s_running = false;

static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    (void)arg;
    (void)event_data;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi station connected; claiming exclusive Wi-Fi transport lock");
        if (s_controller != NULL && s_controller->transport != NULL && s_lock != NULL) {
            if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) == pdTRUE) {
                (void)ev2g_transport_claim(s_controller->transport, EV2G_TRANSPORT_WIFI);
                xSemaphoreGive(s_lock);
            }
        }
    }
}

esp_err_t ev2g_wifi_transport_start(ev2g_controller_t *controller, SemaphoreHandle_t lock)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_running) {
        return ESP_OK;
    }

    s_controller = controller;
    s_lock = lock;

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_event_handler_instance_register(
        WIFI_EVENT,
        WIFI_EVENT_AP_STACONNECTED,
        &wifi_event_handler,
        NULL,
        &s_event_instance
    );
    if (err != ESP_OK) {
        return err;
    }

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.ap.ssid, CONFIG_EV2G_WIFI_SSID, sizeof(wifi_config.ap.ssid) - 1);
    wifi_config.ap.ssid_len = (uint8_t)strlen((const char *)wifi_config.ap.ssid);
    strncpy((char *)wifi_config.ap.password, CONFIG_EV2G_WIFI_PASSWORD, sizeof(wifi_config.ap.password) - 1);
    wifi_config.ap.channel = CONFIG_EV2G_WIFI_CHANNEL;
    wifi_config.ap.max_connection = CONFIG_EV2G_WIFI_MAX_STA_CONN;
    wifi_config.ap.authmode = (strlen(CONFIG_EV2G_WIFI_PASSWORD) == 0)
                                  ? WIFI_AUTH_OPEN
                                  : WIFI_AUTH_WPA2_PSK;

    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
    if (err != ESP_OK) {
        return err;
    }
    err = esp_wifi_start();
    if (err != ESP_OK) {
        return err;
    }

    err = ev2g_ws_server_start(controller, lock);
    if (err != ESP_OK) {
        (void)esp_wifi_stop();
        (void)esp_wifi_deinit();
        return err;
    }

    s_running = true;
    ESP_LOGI(TAG, "Wi-Fi SoftAP + WebSocket server started: SSID=%s", CONFIG_EV2G_WIFI_SSID);
    return ESP_OK;
}

esp_err_t ev2g_wifi_transport_stop(void)
{
    if (!s_running) {
        return ESP_OK;
    }
    s_running = false;
    (void)ev2g_ws_server_stop();
    if (s_event_instance != NULL) {
        (void)esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, s_event_instance);
        s_event_instance = NULL;
    }
    (void)esp_wifi_stop();
    (void)esp_wifi_deinit();
    ESP_LOGI(TAG, "Wi-Fi transport stopped (unused radio powered down)");
    return ESP_OK;
}
