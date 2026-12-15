#ifndef EV2G_BATTERY_H
#define EV2G_BATTERY_H

#include <stdbool.h>
#include <stdint.h>

#include "ev2g_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EV2G_ADC_MAX_RAW       4095U
#define EV2G_ADC_VREF_MV       3300U
#define EV2G_LOW_BATTERY_PCT   40U

typedef struct {
    uint16_t raw_adc;
    uint32_t millivolts;
    uint8_t percent;
    bool low_power;
} ev2g_battery_reading_t;

/**
 * Convert a 12-bit ADC raw reading (0..4095) into integer millivolts (0..3300).
 * Values above EV2G_ADC_MAX_RAW are clamped to EV2G_ADC_MAX_RAW.
 */
uint32_t ev2g_adc_raw_to_mv(uint16_t raw);

/**
 * Convert scaled battery divider voltage in millivolts to State-of-Charge (%).
 *
 * Uses inclusive lower bounds so exact threshold voltages (e.g., 2000 mV,
 * 1800 mV, 1500 mV, 1200 mV) never fall through to the low-power branch.
 */
uint8_t ev2g_mv_to_soc_percent(uint32_t millivolts);

/**
 * Sample the battery ADC channel via the HAL and populate a structured reading.
 */
ev2g_status_t ev2g_battery_read(const ev2g_hal_t *hal, ev2g_battery_reading_t *out);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_BATTERY_H */
