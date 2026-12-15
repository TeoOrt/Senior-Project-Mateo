#ifndef EV2G_HAL_H
#define EV2G_HAL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    EV2G_OK = 0,
    EV2G_ERR_INVALID_ARG = -1,
    EV2G_ERR_HAL = -2,
    EV2G_ERR_BUFFER_TOO_SMALL = -3,
    EV2G_ERR_SAFETY_INTERLOCK = -4,
    EV2G_ERR_TRANSPORT_LOCKED = -5,
} ev2g_status_t;

typedef enum {
    EV2G_RELAY_GRID_CHARGE = 0,
    EV2G_RELAY_HOUSE_1 = 1,
    EV2G_RELAY_HOUSE_2 = 2,
    EV2G_RELAY_COUNT = 3,
} ev2g_relay_id_t;

typedef enum {
    EV2G_ADC_BATTERY = 0,
    EV2G_ADC_HOUSE_1 = 1,
    EV2G_ADC_HOUSE_2 = 2,
    EV2G_ADC_AUX = 3,
    EV2G_ADC_COUNT = 4,
} ev2g_adc_channel_t;

/**
 * Hardware Abstraction Layer (HAL) injected into ev2g_core.
 *
 * Production firmware supplies an ESP-IDF implementation (main/esp32_hal.c).
 * Host unit tests supply a deterministic fake (test/fake_hal.c).
 */
typedef struct {
    void *ctx;
    ev2g_status_t (*set_relay_pin)(void *ctx, ev2g_relay_id_t relay, bool active);
    ev2g_status_t (*set_status_led)(void *ctx, bool on);
    ev2g_status_t (*read_adc_raw)(void *ctx, ev2g_adc_channel_t channel, uint16_t *out_raw);
    void (*log_info)(void *ctx, const char *message);
} ev2g_hal_t;

#ifdef __cplusplus
}
#endif

#endif /* EV2G_HAL_H */
