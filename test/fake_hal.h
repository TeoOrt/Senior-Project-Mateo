#ifndef EV2G_FAKE_HAL_H
#define EV2G_FAKE_HAL_H

#include <stdbool.h>
#include <stdint.h>

#include "ev2g_hal.h"

typedef struct {
    bool relay_pins[EV2G_RELAY_COUNT];
    bool status_led;
    uint16_t adc_raw[EV2G_ADC_COUNT];
    uint32_t relay_write_count;
    uint32_t led_write_count;
    uint32_t adc_read_count;
    bool fail_next_relay_write;
    bool fail_next_adc_read;
} fake_hal_state_t;

void fake_hal_init(fake_hal_state_t *state, ev2g_hal_t *out_hal);

#endif /* EV2G_FAKE_HAL_H */
