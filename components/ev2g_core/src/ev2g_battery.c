#include "ev2g_battery.h"

#include <stddef.h>

uint32_t ev2g_adc_raw_to_mv(uint16_t raw)
{
    uint32_t clamped = (raw > EV2G_ADC_MAX_RAW) ? EV2G_ADC_MAX_RAW : (uint32_t)raw;
    uint64_t scaled = ((uint64_t)clamped * (uint64_t)EV2G_ADC_VREF_MV) +
                      ((uint64_t)EV2G_ADC_MAX_RAW / 2U);
    return (uint32_t)(scaled / (uint64_t)EV2G_ADC_MAX_RAW);
}

uint8_t ev2g_mv_to_soc_percent(uint32_t millivolts)
{
    if (millivolts >= 2400U) {
        return 90U;
    }
    if (millivolts >= 2000U) {
        return 80U;
    }
    if (millivolts >= 1800U) {
        return 70U;
    }
    if (millivolts >= 1500U) {
        return 60U;
    }
    if (millivolts >= 1200U) {
        return 50U;
    }
    return EV2G_LOW_BATTERY_PCT;
}

ev2g_status_t ev2g_battery_read(const ev2g_hal_t *hal, ev2g_battery_reading_t *out)
{
    if (hal == NULL || hal->read_adc_raw == NULL || out == NULL) {
        return EV2G_ERR_INVALID_ARG;
    }

    uint16_t raw = 0U;
    ev2g_status_t st = hal->read_adc_raw(hal->ctx, EV2G_ADC_BATTERY, &raw);
    if (st != EV2G_OK) {
        return st;
    }

    uint32_t mv = ev2g_adc_raw_to_mv(raw);
    uint8_t pct = ev2g_mv_to_soc_percent(mv);

    out->raw_adc = raw;
    out->millivolts = mv;
    out->percent = pct;
    out->low_power = (pct <= EV2G_LOW_BATTERY_PCT);
    return EV2G_OK;
}
