#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "ev2g_battery.h"
#include "ev2g_events.h"
#include "ev2g_http.h"
#include "ev2g_relays.h"
#include "ev2g_telemetry.h"
#include "fake_hal.h"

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

int main(void)
{
    test_battery_thresholds_no_boundary_fallthrough();
    test_battery_read_via_fake_hal();
    test_relays_safe_boot_and_hal_error_handling();
    test_telemetry_filter_hysteresis_and_load_shed_interlock();
    test_consecutive_adc_faults_latch_safe_off();
    test_event_ring_buffer_wraparound_and_api();
    test_http_parser_and_routes();
    printf("All EV2G host tests passed!\n");
    return 0;
}
