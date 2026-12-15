#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ev2g_battery.h"
#include "ev2g_events.h"
#include "ev2g_http.h"
#include "ev2g_protocol.h"
#include "ev2g_relays.h"
#include "ev2g_rt_actor.h"
#include "ev2g_rt_queue.h"
#include "ev2g_rt_snapshot.h"
#include "ev2g_telemetry.h"
#include "ev2g_transport.h"
#include "fake_hal.h"
#include "fake_rt_os.h"

static void test_battery_thresholds_no_boundary_fallthrough(void)
{
    assert(ev2g_mv_to_soc_percent(3300U) == 90U);
    assert(ev2g_mv_to_soc_percent(2400U) == 90U);
    assert(ev2g_mv_to_soc_percent(2399U) == 80U);
    assert(ev2g_mv_to_soc_percent(2000U) == 80U);
    assert(ev2g_mv_to_soc_percent(1999U) == 70U);
    assert(ev2g_mv_to_soc_percent(1800U) == 70U);
    assert(ev2g_mv_to_soc_percent(1799U) == 60U);
    assert(ev2g_mv_to_soc_percent(1500U) == 60U);
    assert(ev2g_mv_to_soc_percent(1499U) == 50U);
    assert(ev2g_mv_to_soc_percent(1200U) == 50U);
    assert(ev2g_mv_to_soc_percent(1199U) == 40U);
    assert(ev2g_mv_to_soc_percent(0U) == 40U);

    assert(ev2g_adc_raw_to_mv(0U) == 0U);
    assert(ev2g_adc_raw_to_mv(4095U) == 3300U);
    assert(ev2g_adc_raw_to_mv(5000U) == 3300U);
}

static void test_battery_read_via_fake_hal(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);

    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U;
    ev2g_battery_reading_t reading;
    assert(ev2g_battery_read(&hal, &reading) == EV2G_OK);
    assert(reading.raw_adc == 3100U);
    assert(reading.percent == 90U);
    assert(!reading.low_power);

    hw.adc_raw[EV2G_ADC_BATTERY] = 1000U;
    assert(ev2g_battery_read(&hal, &reading) == EV2G_OK);
    assert(reading.percent == 40U);
    assert(reading.low_power);

    hw.fail_next_adc_read = true;
    assert(ev2g_battery_read(&hal, &reading) == EV2G_ERR_HAL);
}

static void test_relays_safe_boot_and_hal_error_handling(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);

    hw.relay_pins[EV2G_RELAY_GRID_CHARGE] = true;
    hw.relay_pins[EV2G_RELAY_HOUSE_1] = true;
    hw.relay_pins[EV2G_RELAY_HOUSE_2] = true;
    hw.status_led = true;

    ev2g_controller_t ctrl;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);
    assert(!hw.relay_pins[EV2G_RELAY_GRID_CHARGE]);
    assert(!hw.relay_pins[EV2G_RELAY_HOUSE_1]);
    assert(!hw.relay_pins[EV2G_RELAY_HOUSE_2]);
    assert(!hw.status_led);

    bool state = false;
    assert(ev2g_controller_toggle_relay(&ctrl, EV2G_RELAY_GRID_CHARGE, &state) == EV2G_OK);
    assert(state == true);
    assert(hw.relay_pins[EV2G_RELAY_GRID_CHARGE] == true);
    assert(hw.status_led == true);

    hw.fail_next_relay_write = true;
    assert(ev2g_controller_toggle_relay(&ctrl, EV2G_RELAY_HOUSE_1, &state) == EV2G_ERR_HAL);
    bool house1 = true;
    assert(ev2g_controller_get_relay(&ctrl, EV2G_RELAY_HOUSE_1, &house1) == EV2G_OK);
    assert(house1 == false);

    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_HOUSE_2, true) == EV2G_OK);
    assert(ev2g_controller_all_off(&ctrl) == EV2G_OK);
    assert(!hw.relay_pins[EV2G_RELAY_GRID_CHARGE]);
    assert(!hw.relay_pins[EV2G_RELAY_HOUSE_2]);
    assert(!hw.status_led);
}

static void test_telemetry_filter_hysteresis_and_load_shed_interlock(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);

    ev2g_controller_t ctrl;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);

    /* Warm filter at ~2498 mV and turn House 1 + House 2 ON */
    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U;
    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    }
    assert(ctrl.telemetry.mode == EV2G_SYS_NORMAL);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_HOUSE_1, true) == EV2G_OK);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_HOUSE_2, true) == EV2G_OK);

    /* Single noisy low spike must NOT trip load shedding */
    hw.adc_raw[EV2G_ADC_BATTERY] = 800U;
    assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    assert(ctrl.telemetry.mode == EV2G_SYS_NORMAL);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == true);

    /* Sustained low voltage (<1200 mV) trips LOW_BATTERY_SHED and sheds both houses */
    hw.adc_raw[EV2G_ADC_BATTERY] = 1300U; /* ~1047 mV */
    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    }
    assert(ctrl.telemetry.mode == EV2G_SYS_LOW_BATTERY_SHED);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == false);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_2] == false);

    /* Interlock blocks House relays, but allows Grid/Charge so battery can recharge */
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_HOUSE_1, true) == EV2G_ERR_SAFETY_INTERLOCK);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_GRID_CHARGE, true) == EV2G_OK);

    /* HTTP returns 409 Conflict when safety interlock blocks relay */
    char body[512];
    ev2g_http_response_t resp;
    assert(ev2g_http_handle_route(&ctrl, "POST", "/api/relay/house1", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.status_code == 409U);

    /* Hysteresis deadband: ~1289 mV (<1350 mV) stays in LOW_BATTERY_SHED */
    hw.adc_raw[EV2G_ADC_BATTERY] = 1600U;
    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    }
    assert(ctrl.telemetry.mode == EV2G_SYS_LOW_BATTERY_SHED);

    /* Above 1350 mV exits LOW_BATTERY_SHED back to NORMAL */
    hw.adc_raw[EV2G_ADC_BATTERY] = 2000U; /* ~1612 mV */
    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    }
    assert(ctrl.telemetry.mode == EV2G_SYS_NORMAL);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_HOUSE_1, true) == EV2G_OK);
}

static void test_consecutive_adc_faults_latch_safe_off(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);

    ev2g_controller_t ctrl;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_GRID_CHARGE, true) == EV2G_OK);

    for (unsigned i = 0U; i < EV2G_MAX_CONSECUTIVE_FAULTS; ++i) {
        hw.fail_next_adc_read = true;
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_ERR_HAL);
    }

    assert(ctrl.telemetry.mode == EV2G_SYS_FAULT_SAFE_OFF);
    assert(hw.relay_pins[EV2G_RELAY_GRID_CHARGE] == false);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_GRID_CHARGE, true) == EV2G_ERR_SAFETY_INTERLOCK);

    /* Explicit fault clear restores NORMAL */
    assert(ev2g_controller_clear_fault(&ctrl) == EV2G_OK);
    assert(ctrl.telemetry.mode == EV2G_SYS_NORMAL);
    assert(ev2g_controller_set_relay(&ctrl, EV2G_RELAY_GRID_CHARGE, true) == EV2G_OK);
}

static void test_event_ring_buffer_wraparound_and_api(void)
{
    ev2g_event_log_t log;
    ev2g_event_log_init(&log);
    for (uint32_t i = 0U; i < 25U; ++i) {
        ev2g_event_log_push(&log, EV2G_EVT_RELAY_CHANGED, i, i * 2U);
    }
    assert(ev2g_event_log_count(&log) == EV2G_EVENT_RING_CAPACITY);
    const ev2g_event_t *oldest = ev2g_event_log_get_oldest(&log, 0U);
    assert(oldest != NULL);
    assert(oldest->seq == 10U); /* 25 - 16 + 1 */
}

static void test_http_parser_and_routes(void)
{
    char method[16];
    char path[64];

    assert(ev2g_http_parse_request_line("GET /", 5U, method, sizeof(method), path, sizeof(path)) == EV2G_OK);
    assert(strcmp(method, "GET") == 0);
    assert(strcmp(path, "/") == 0);

    assert(ev2g_http_parse_request_line("POST /api/relay/house1?x=1 HTTP/1.1\r\n", 37U,
                                        method, sizeof(method), path, sizeof(path)) == EV2G_OK);
    assert(strcmp(method, "POST") == 0);
    assert(strcmp(path, "/api/relay/house1") == 0);

    assert(ev2g_http_parse_request_line("", 0U, method, sizeof(method), path, sizeof(path)) == EV2G_ERR_INVALID_ARG);
    assert(ev2g_http_parse_request_line("GET", 3U, method, sizeof(method), path, sizeof(path)) == EV2G_ERR_INVALID_ARG);
    assert(ev2g_http_parse_request_line("GET no-slash", 12U, method, sizeof(method), path, sizeof(path)) == EV2G_ERR_INVALID_ARG);

    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);
    hw.adc_raw[EV2G_ADC_BATTERY] = 2600U;

    ev2g_controller_t ctrl;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);

    char body[1024];
    ev2g_http_response_t resp;

    assert(ev2g_http_handle_route(&ctrl, "GET", "/", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.content_kind == EV2G_CONTENT_HTML_INDEX);

    assert(ev2g_http_handle_route(&ctrl, "GET", "/2", body, sizeof(body), &resp) == EV2G_OK);
    assert(strcmp(body, "1") == 0);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == true);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_2] == false);

    assert(ev2g_http_handle_route(&ctrl, "GET", "/3", body, sizeof(body), &resp) == EV2G_OK);
    assert(strcmp(body, "1") == 0);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_2] == true);

    assert(ev2g_http_handle_route(&ctrl, "GET", "/1", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.body_len == strlen(body));
    assert(strstr(body, "80%") != NULL);

    assert(ev2g_http_handle_route(&ctrl, "GET", "/api/events", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.status_code == 200U);
    assert(strstr(body, "BOOT_SAFE") != NULL);

    assert(ev2g_http_handle_route(&ctrl, "POST", "/api/emergency-off", body, sizeof(body), &resp) == EV2G_OK);
    assert(strstr(body, "\"house1\":false") != NULL);
    assert(strstr(body, "\"house2\":false") != NULL);

    assert(ev2g_http_handle_route(&ctrl, "GET", "/does-not-exist", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.status_code == 404U);
}

static void test_transport_lock_wifi_shuts_down_ble(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);
    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U;

    fake_transport_state_t tr_hw;
    ev2g_transport_hal_t tr_hal;
    fake_transport_hal_init(&tr_hw, &tr_hal);

    ev2g_controller_t ctrl;
    ev2g_transport_manager_t mgr;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);
    assert(ev2g_transport_init(&mgr, &tr_hal, &ctrl.events) == EV2G_OK);
    ev2g_controller_attach_transport(&ctrl, &mgr);

    /* Startup selection: both Wi-Fi and BLE listening */
    assert(mgr.state == EV2G_TRANSPORT_SELECTING);
    assert(tr_hw.wifi_running == true);
    assert(tr_hw.ble_running == true);

    /* First HTTP request over Wi-Fi locks to WIFI and stops BLE radio */
    char body[512];
    ev2g_http_response_t resp;
    assert(ev2g_http_handle_route(&ctrl, "GET", "/api/state", body, sizeof(body), &resp) == EV2G_OK);
    assert(resp.status_code == 200U);
    assert(mgr.state == EV2G_TRANSPORT_LOCKED);
    assert(mgr.active == EV2G_TRANSPORT_WIFI);
    assert(tr_hw.wifi_running == true);
    assert(tr_hw.ble_running == false);
    assert(tr_hw.ble_stop_count == 1U);
    assert(strstr(body, "\"active\":\"WIFI\"") != NULL);

    /* BLE commands are now rejected */
    size_t ble_len = 0U;
    assert(ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_BLE, "HOUSE1", 6U, body, sizeof(body), &ble_len) == EV2G_ERR_TRANSPORT_LOCKED);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == false);
}

static void test_transport_lock_ble_shuts_down_wifi_and_runs_commands(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);
    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U;

    fake_transport_state_t tr_hw;
    ev2g_transport_hal_t tr_hal;
    fake_transport_hal_init(&tr_hw, &tr_hal);

    ev2g_controller_t ctrl;
    ev2g_transport_manager_t mgr;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);
    assert(ev2g_transport_init(&mgr, &tr_hal, &ctrl.events) == EV2G_OK);
    ev2g_controller_attach_transport(&ctrl, &mgr);

    /* First BLE command locks to BLE and powers down Wi-Fi */
    char resp_buf[512];
    size_t resp_len = 0U;
    assert(ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_BLE, "  house1 \n", 10U, resp_buf, sizeof(resp_buf), &resp_len) == EV2G_OK);
    assert(mgr.state == EV2G_TRANSPORT_LOCKED);
    assert(mgr.active == EV2G_TRANSPORT_BLE);
    assert(tr_hw.ble_running == true);
    assert(tr_hw.wifi_running == false);
    assert(tr_hw.wifi_stop_count == 1U);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == true);
    assert(strstr(resp_buf, "\"active\":\"BLE\"") != NULL);

    /* Subsequent WebSocket/HTTP requests over Wi-Fi are blocked */
    assert(ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_WIFI, "HOUSE2", 6U, resp_buf, sizeof(resp_buf), &resp_len) == EV2G_ERR_TRANSPORT_LOCKED);
    ev2g_http_response_t http_resp;
    assert(ev2g_http_handle_route(&ctrl, "POST", "/api/relay/house2", resp_buf, sizeof(resp_buf), &http_resp) == EV2G_OK);
    assert(http_resp.status_code == 403U);
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_2] == false);

    /* Safety interlocks still protect BLE commands during low battery */
    hw.adc_raw[EV2G_ADC_BATTERY] = 1200U; /* ~967 mV */
    for (unsigned i = 0U; i < EV2G_FILTER_WINDOW; ++i) {
        assert(ev2g_controller_poll_telemetry(&ctrl) == EV2G_OK);
    }
    assert(hw.relay_pins[EV2G_RELAY_HOUSE_1] == false);
    assert(ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_BLE, "HOUSE1", 6U, resp_buf, sizeof(resp_buf), &resp_len) == EV2G_ERR_SAFETY_INTERLOCK);
    assert(ev2g_protocol_handle_message(&ctrl, EV2G_TRANSPORT_BLE, "GRID", 4U, resp_buf, sizeof(resp_buf), &resp_len) == EV2G_OK);
    assert(hw.relay_pins[EV2G_RELAY_GRID_CHARGE] == true);
}

typedef struct {
    uint32_t wifi_pushes;
    uint32_t ble_pushes;
    char last_frame[512];
} fake_push_capture_t;

static ev2g_status_t fake_publish_cb(
    void *ctx,
    ev2g_transport_id_t transport,
    const char *frame,
    size_t len
)
{
    fake_push_capture_t *cap = (fake_push_capture_t *)ctx;
    if (transport == EV2G_TRANSPORT_WIFI) {
        cap->wifi_pushes++;
    } else if (transport == EV2G_TRANSPORT_BLE) {
        cap->ble_pushes++;
    }
    size_t n = (len < sizeof(cap->last_frame) - 1U) ? len : (sizeof(cap->last_frame) - 1U);
    memcpy(cap->last_frame, frame, n);
    cap->last_frame[n] = '\0';
    return EV2G_OK;
}

static void test_upward_telemetry_stream_targets_locked_transport_only(void)
{
    fake_hal_state_t hw;
    ev2g_hal_t hal;
    fake_hal_init(&hw, &hal);
    hw.adc_raw[EV2G_ADC_BATTERY] = 3100U;

    fake_transport_state_t tr_hw;
    ev2g_transport_hal_t tr_hal;
    fake_transport_hal_init(&tr_hw, &tr_hal);

    ev2g_controller_t ctrl;
    ev2g_transport_manager_t mgr;
    assert(ev2g_controller_init(&ctrl, &hal) == EV2G_OK);
    assert(ev2g_transport_init(&mgr, &tr_hal, &ctrl.events) == EV2G_OK);
    ev2g_controller_attach_transport(&ctrl, &mgr);

    fake_push_capture_t cap;
    memset(&cap, 0, sizeof(cap));
    ev2g_push_sink_t sink = { .ctx = &cap, .publish = fake_publish_cb };

    /* While SELECTING, upward telemetry publishes to both */
    assert(ev2g_protocol_publish_telemetry(&ctrl, &sink, 1U) == EV2G_OK);
    assert(cap.wifi_pushes == 1U);
    assert(cap.ble_pushes == 1U);
    assert(strstr(cap.last_frame, "\"type\":\"telemetry\"") != NULL);
    assert(strstr(cap.last_frame, "\"seq\":1") != NULL);

    /* Lock to BLE: upward telemetry pushes ONLY to BLE, never Wi-Fi */
    assert(ev2g_transport_claim(&mgr, EV2G_TRANSPORT_BLE) == EV2G_OK);
    assert(ev2g_protocol_publish_telemetry(&ctrl, &sink, 2U) == EV2G_OK);
    assert(cap.wifi_pushes == 1U);
    assert(cap.ble_pushes == 2U);
    assert(strstr(cap.last_frame, "\"seq\":2") != NULL);
}

typedef struct {
    uint32_t msg_sum;
    uint32_t tick_count;
} test_actor_state_t;

static void test_actor_on_msg(void *ctx, const ev2g_rt_msg_t *msg)
{
    test_actor_state_t *st = (test_actor_state_t *)ctx;
    st->msg_sum += msg->source_id;
}

static void test_actor_on_tick(void *ctx)
{
    test_actor_state_t *st = (test_actor_state_t *)ctx;
    st->tick_count++;
}

static void test_rt_queue_burst_backpressure_and_drop_oldest(void)
{
    const ev2g_rt_os_t *os = ev2g_fake_rt_os();

    /* 1. Reject-on-overflow protects ESP32 from 1000-client command floods */
    ev2g_rt_queue_t q;
    assert(ev2g_rt_queue_init(&q, os, EV2G_RT_OVERFLOW_REJECT) == EV2G_RT_OK);

    for (uint32_t i = 0U; i < 1000U; ++i) {
        ev2g_rt_msg_t m;
        memset(&m, 0, sizeof(m));
        m.msg_type = 1U;
        m.source_id = i;
        ev2g_rt_status_t st = ev2g_rt_queue_push(&q, &m);
        if (i < EV2G_RT_QUEUE_CAPACITY) {
            assert(st == EV2G_RT_OK);
        } else {
            assert(st == EV2G_RT_ERR_QUEUE_FULL);
        }
    }
    assert(ev2g_rt_queue_depth(&q) == EV2G_RT_QUEUE_CAPACITY);
    assert(ev2g_rt_queue_dropped(&q) == (1000U - EV2G_RT_QUEUE_CAPACITY));

    /* FIFO order preserved for accepted commands */
    for (uint32_t i = 0U; i < EV2G_RT_QUEUE_CAPACITY; ++i) {
        ev2g_rt_msg_t out;
        assert(ev2g_rt_queue_pop(&q, &out, 0U) == EV2G_RT_OK);
        assert(out.source_id == i);
    }
    ev2g_rt_queue_deinit(&q);

    /* 2. Drop-oldest keeps the freshest 32 items under burst load */
    assert(ev2g_rt_queue_init(&q, os, EV2G_RT_OVERFLOW_DROP_OLDEST) == EV2G_RT_OK);
    for (uint32_t i = 0U; i < 100U; ++i) {
        ev2g_rt_msg_t m;
        memset(&m, 0, sizeof(m));
        m.source_id = i;
        assert(ev2g_rt_queue_push(&q, &m) == EV2G_RT_OK);
    }
    assert(ev2g_rt_queue_depth(&q) == EV2G_RT_QUEUE_CAPACITY);
    assert(ev2g_rt_queue_dropped(&q) == (100U - EV2G_RT_QUEUE_CAPACITY));

    ev2g_rt_msg_t first;
    assert(ev2g_rt_queue_pop(&q, &first, 0U) == EV2G_RT_OK);
    assert(first.source_id == (100U - EV2G_RT_QUEUE_CAPACITY));
    ev2g_rt_queue_deinit(&q);
}

static void test_rt_snapshot_bus_latest_wins_under_slow_consumer(void)
{
    const ev2g_rt_os_t *os = ev2g_fake_rt_os();
    ev2g_rt_snapshot_t snap;
    assert(ev2g_rt_snapshot_init(&snap, os) == EV2G_RT_OK);

    /* Producer publishes 500 updates rapidly; slow consumer skips straight to #500 */
    char frame[64];
    uint32_t last_pub_seq = 0U;
    for (uint32_t i = 1U; i <= 500U; ++i) {
        int n = snprintf(frame, sizeof(frame), "{\"seq\":%lu}", (unsigned long)i);
        assert(n > 0);
        assert(ev2g_rt_snapshot_publish(&snap, frame, (size_t)n, &last_pub_seq) == EV2G_RT_OK);
    }
    assert(last_pub_seq == 500U);

    uint32_t consumer_seq = 0U;
    char out[64];
    size_t out_len = 0U;
    assert(ev2g_rt_snapshot_read_latest(&snap, &consumer_seq, out, sizeof(out), &out_len) == EV2G_RT_OK);
    assert(consumer_seq == 500U);
    assert(strcmp(out, "{\"seq\":500}") == 0);

    /* No duplicate delivery until a newer frame arrives */
    assert(ev2g_rt_snapshot_read_latest(&snap, &consumer_seq, out, sizeof(out), &out_len) == EV2G_RT_ERR_NO_DATA);
    ev2g_rt_snapshot_deinit(&snap);
}

static void test_rt_actor_single_owner_dispatch_and_tick(void)
{
    const ev2g_rt_os_t *os = ev2g_fake_rt_os();
    test_actor_state_t st = {0};
    ev2g_rt_actor_t actor;
    assert(ev2g_rt_actor_init(&actor, os, EV2G_RT_OVERFLOW_REJECT, test_actor_on_msg, test_actor_on_tick, &st, 50U) == EV2G_RT_OK);

    ev2g_rt_msg_t m1 = { .source_id = 10U };
    ev2g_rt_msg_t m2 = { .source_id = 25U };
    assert(ev2g_rt_actor_post(&actor, &m1) == EV2G_RT_OK);
    assert(ev2g_rt_actor_post(&actor, &m2) == EV2G_RT_OK);

    assert(ev2g_rt_actor_step(&actor, 0U) == EV2G_RT_OK);
    assert(ev2g_rt_actor_step(&actor, 0U) == EV2G_RT_OK);
    assert(st.msg_sum == 35U);
    assert(st.tick_count == 0U);

    /* Empty inbox triggers periodic tick */
    assert(ev2g_rt_actor_step(&actor, 0U) == EV2G_RT_OK);
    assert(st.tick_count == 1U);
    ev2g_rt_queue_deinit(&actor.inbox);
}

int main(void)
{
    test_battery_thresholds_no_boundary_fallthrough();
    test_battery_read_via_fake_hal();
    test_relays_safe_boot_and_hal_error_handling();
    test_telemetry_filter_hysteresis_and_load_shed_interlock();
    test_consecutive_adc_faults_latch_safe_off();
    test_event_ring_buffer_wraparound_and_api();
    test_http_parser_and_routes();
    test_transport_lock_wifi_shuts_down_ble();
    test_transport_lock_ble_shuts_down_wifi_and_runs_commands();
    test_upward_telemetry_stream_targets_locked_transport_only();
    test_rt_queue_burst_backpressure_and_drop_oldest();
    test_rt_snapshot_bus_latest_wins_under_slow_consumer();
    test_rt_actor_single_owner_dispatch_and_tick();
    printf("All EV2G host tests passed!\n");
    return 0;
}
