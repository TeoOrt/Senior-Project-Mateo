#include "wifi_ap.h"

#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"

static const char *TAG = "ev2g_wifi";

esp_err_t ev2g_wifi_ap_start(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) {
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

    ESP_LOGI(TAG, "SoftAP started: SSID=%s channel=%d", CONFIG_EV2G_WIFI_SSID, CONFIG_EV2G_WIFI_CHANNEL);
    return ESP_OK;
}
