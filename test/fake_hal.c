#include "fake_hal.h"

#include <string.h>

static ev2g_status_t fake_set_relay_pin(void *ctx, ev2g_relay_id_t relay, bool active)
{
    fake_hal_state_t *st = (fake_hal_state_t *)ctx;
    if (st == NULL || relay < EV2G_RELAY_GRID_CHARGE || relay >= EV2G_RELAY_COUNT) {
        return EV2G_ERR_INVALID_ARG;
    }
    st->relay_write_count++;
    if (st->fail_next_relay_write) {
        st->fail_next_relay_write = false;
        return EV2G_ERR_HAL;
    }
    st->relay_pins[(int)relay] = active;
    return EV2G_OK;
}

static ev2g_status_t fake_set_status_led(void *ctx, bool on)
{
    fake_hal_state_t *st = (fake_hal_state_t *)ctx;
    if (st == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }
    st->led_write_count++;
    st->status_led = on;
    return EV2G_OK;
}

static ev2g_status_t fake_read_adc_raw(void *ctx, ev2g_adc_channel_t channel, uint16_t *out_raw)
{
    fake_hal_state_t *st = (fake_hal_state_t *)ctx;
    if (st == NULL || out_raw == NULL || channel < EV2G_ADC_BATTERY || channel >= EV2G_ADC_COUNT) {
        return EV2G_ERR_INVALID_ARG;
    }
    st->adc_read_count++;
    if (st->fail_next_adc_read) {
        st->fail_next_adc_read = false;
        return EV2G_ERR_HAL;
    }
    *out_raw = st->adc_raw[(int)channel];
    return EV2G_OK;
}

static void fake_log_info(void *ctx, const char *message)
{
    (void)ctx;
    (void)message;
}

static ev2g_status_t fake_transport_start(void *ctx, ev2g_transport_id_t transport)
{
    fake_transport_state_t *st = (fake_transport_state_t *)ctx;
    if (st == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }
    if (transport == EV2G_TRANSPORT_WIFI) {
        st->wifi_running = true;
        st->wifi_start_count++;
        return EV2G_OK;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        st->ble_running = true;
        st->ble_start_count++;
        return EV2G_OK;
    }
    return EV2G_ERR_INVALID_ARG;
}

static ev2g_status_t fake_transport_stop(void *ctx, ev2g_transport_id_t transport)
{
    fake_transport_state_t *st = (fake_transport_state_t *)ctx;
    if (st == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }
    if (transport == EV2G_TRANSPORT_WIFI) {
        st->wifi_running = false;
        st->wifi_stop_count++;
        return EV2G_OK;
    }
    if (transport == EV2G_TRANSPORT_BLE) {
        st->ble_running = false;
        st->ble_stop_count++;
        return EV2G_OK;
    }
    return EV2G_ERR_INVALID_ARG;
}

void fake_hal_init(fake_hal_state_t *state, ev2g_hal_t *out_hal)
{
    memset(state, 0, sizeof(*state));
    out_hal->ctx = state;
    out_hal->set_relay_pin = fake_set_relay_pin;
    out_hal->set_status_led = fake_set_status_led;
    out_hal->read_adc_raw = fake_read_adc_raw;
    out_hal->log_info = fake_log_info;
}

void fake_transport_hal_init(fake_transport_state_t *state, ev2g_transport_hal_t *out_hal)
{
    memset(state, 0, sizeof(*state));
    out_hal->ctx = state;
    out_hal->start = fake_transport_start;
    out_hal->stop = fake_transport_stop;
}
