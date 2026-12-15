#include "ev2g_ble_transport.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "esp_log.h"
#include "ev2g_protocol.h"
#include "ev2g_transport.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "ev2g_ble";

/* Custom 128-bit EV2G Service UUID: e2a10001-4556-3247-8000-00805f9b34fb */
static const ble_uuid128_t s_ev2g_svc_uuid = BLE_UUID128_INIT(
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x47, 0x32, 0x56, 0x45, 0x01, 0x00, 0xa1, 0xe2
);

/* Command/Telemetry Characteristic UUID: e2a10002-4556-3247-8000-00805f9b34fb */
static const ble_uuid128_t s_ev2g_chr_uuid = BLE_UUID128_INIT(
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x47, 0x32, 0x56, 0x45, 0x02, 0x00, 0xa1, 0xe2
);

static ev2g_controller_t *s_controller = NULL;
static SemaphoreHandle_t s_lock = NULL;
static uint8_t s_own_addr_type = 0;
static uint16_t s_chr_val_handle = 0;
static uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static bool s_notify_enabled = false;
static bool s_running = false;
static char s_last_response[512] = "{\"type\":\"status\",\"status\":\"ready\"}";
static size_t s_last_response_len = 34U;

static void start_advertising(void);

static int gatt_chr_access_cb(
    uint16_t conn_handle,
    uint16_t attr_handle,
    struct ble_gatt_access_ctxt *ctxt,
    void *arg
)
{
    (void)attr_handle;
    (void)arg;

    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        int rc = os_mbuf_append(ctxt->om, s_last_response, (uint16_t)s_last_response_len);
        return (rc == 0) ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
    }

    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        char cmd_buf[128];
        uint16_t rx_len = OS_MBUF_PKTLEN(ctxt->om);
        if (rx_len == 0U || rx_len >= sizeof(cmd_buf)) {
            return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        }
        uint16_t copied = 0U;
        int rc = ble_hs_mbuf_to_flat(ctxt->om, cmd_buf, rx_len, &copied);
        if (rc != 0) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        cmd_buf[copied] = '\0';

        if (s_controller == NULL || s_lock == NULL) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
            return BLE_ATT_ERR_UNLIKELY;
        }

        size_t out_len = 0U;
        (void)ev2g_protocol_handle_message(
            s_controller,
            EV2G_TRANSPORT_BLE,
            cmd_buf,
            (size_t)copied,
            s_last_response,
            sizeof(s_last_response),
            &out_len
        );
        s_last_response_len = out_len;
        xSemaphoreGive(s_lock);

        struct os_mbuf *om = ble_hs_mbuf_from_flat(s_last_response, (uint16_t)s_last_response_len);
        if (om != NULL) {
            (void)ble_gatts_notify_custom(conn_handle, s_chr_val_handle, om);
        }
        return 0;
    }

    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def s_gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &s_ev2g_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &s_ev2g_chr_uuid.u,
                .access_cb = gatt_chr_access_cb,
                .val_handle = &s_chr_val_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY,
            },
            { 0 },
        },
    },
    { 0 },
};

static int gap_event_cb(struct ble_gap_event *event, void *arg)
{
    (void)arg;

    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                s_conn_handle = event->connect.conn_handle;
                s_notify_enabled = false;
                ESP_LOGI(TAG, "BLE client connected (handle=%u); claiming exclusive BLE lock", s_conn_handle);
                if (s_controller != NULL && s_controller->transport != NULL && s_lock != NULL) {
                    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) == pdTRUE) {
                        ev2g_status_t st = ev2g_transport_claim(s_controller->transport, EV2G_TRANSPORT_BLE);
                        xSemaphoreGive(s_lock);
                        if (st == EV2G_ERR_TRANSPORT_LOCKED) {
                            (void)ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                            s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
                        }
                    }
                }
            } else {
                start_advertising();
            }
            return 0;

        case BLE_GAP_EVENT_SUBSCRIBE:
            if (event->subscribe.attr_handle == s_chr_val_handle) {
                s_notify_enabled = (event->subscribe.cur_notify != 0);
                ESP_LOGI(TAG, "BLE telemetry notifications %s", s_notify_enabled ? "enabled" : "disabled");
            }
            return 0;

        case BLE_GAP_EVENT_DISCONNECT:
            s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            s_notify_enabled = false;
            ESP_LOGI(TAG, "BLE client disconnected");
            if (s_running && s_controller != NULL &&
                (s_controller->transport == NULL ||
                 ev2g_transport_is_allowed(s_controller->transport, EV2G_TRANSPORT_BLE))) {
                start_advertising();
            }
            return 0;

        case BLE_GAP_EVENT_ADV_COMPLETE:
            if (s_running) {
                start_advertising();
            }
            return 0;

        default:
            return 0;
    }
}

static void start_advertising(void)
{
    if (!s_running) {
        return;
    }

    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (const uint8_t *)CONFIG_EV2G_BLE_DEVICE_NAME;
    fields.name_len = (uint8_t)strlen(CONFIG_EV2G_BLE_DEVICE_NAME);
    fields.name_is_complete = 1;
    (void)ble_gap_adv_set_fields(&fields);

    struct ble_gap_adv_params adv_params;
    memset(&adv_params, 0, sizeof(adv_params));
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    int rc = ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER, &adv_params, gap_event_cb, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "ble_gap_adv_start returned %d", rc);
    }
}

static void on_nimble_sync(void)
{
    if (ble_hs_id_infer_auto(0, &s_own_addr_type) != 0) {
        ESP_LOGE(TAG, "Failed to infer BLE address type");
        return;
    }
    start_advertising();
    ESP_LOGI(TAG, "BLE GATT advertising as %s", CONFIG_EV2G_BLE_DEVICE_NAME);
}

static void nimble_host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ev2g_ble_transport_start(ev2g_controller_t *controller, SemaphoreHandle_t lock)
{
    if (controller == NULL || lock == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_running) {
        return ESP_OK;
    }

    s_controller = controller;
    s_lock = lock;
    s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
    s_notify_enabled = false;

    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        return err;
    }

    ble_svc_gap_init();
    ble_svc_gatt_init();
    (void)ble_svc_gap_device_name_set(CONFIG_EV2G_BLE_DEVICE_NAME);

    if (ble_gatts_count_cfg(s_gatt_svcs) != 0 || ble_gatts_add_svcs(s_gatt_svcs) != 0) {
        (void)nimble_port_deinit();
        return ESP_FAIL;
    }

    s_running = true;
    ble_hs_cfg.sync_cb = on_nimble_sync;
    nimble_port_freertos_init(nimble_host_task);
    return ESP_OK;
}

esp_err_t ev2g_ble_transport_stop(void)
{
    if (!s_running) {
        return ESP_OK;
    }
    s_running = false;
    s_notify_enabled = false;
    s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
    (void)ble_gap_adv_stop();
    if (nimble_port_stop() == 0) {
        (void)nimble_port_deinit();
    }
    ESP_LOGI(TAG, "BLE transport stopped (unused radio powered down)");
    return ESP_OK;
}

esp_err_t ev2g_ble_transport_notify(const char *frame, size_t len)
{
    if (!s_running || frame == NULL || len == 0U) {
        return ESP_OK;
    }

    size_t copy_len = (len < sizeof(s_last_response)) ? len : (sizeof(s_last_response) - 1U);
    memcpy(s_last_response, frame, copy_len);
    s_last_response[copy_len] = '\0';
    s_last_response_len = copy_len;

    if (s_conn_handle == BLE_HS_CONN_HANDLE_NONE || !s_notify_enabled) {
        return ESP_OK;
    }

    struct os_mbuf *om = ble_hs_mbuf_from_flat(frame, (uint16_t)copy_len);
    if (om == NULL) {
        return ESP_ERR_NO_MEM;
    }
    int rc = ble_gatts_notify_custom(s_conn_handle, s_chr_val_handle, om);
    return (rc == 0) ? ESP_OK : ESP_FAIL;
}
