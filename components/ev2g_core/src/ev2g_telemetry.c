#include "ev2g_telemetry.h"

#include <string.h>

void ev2g_telemetry_init(ev2g_telemetry_t *tel)
{
    if (tel == NULL) {
        return;
    }
    memset(tel, 0, sizeof(*tel));
    tel->mode = EV2G_SYS_NORMAL;
}

bool ev2g_telemetry_push_mv(ev2g_telemetry_t *tel, uint32_t mv)
{
    if (tel == NULL) {
        return false;
    }

    tel->consecutive_faults = 0U;
    tel->samples_mv[tel->write_idx] = mv;
    tel->write_idx = (tel->write_idx + 1U) % EV2G_FILTER_WINDOW;
    if (tel->sample_count < EV2G_FILTER_WINDOW) {
        tel->sample_count++;
    }

    uint64_t sum = 0U;
    for (size_t i = 0U; i < tel->sample_count; ++i) {
        sum += (uint64_t)tel->samples_mv[i];
    }
    tel->filtered_mv = (uint32_t)(sum / (uint64_t)tel->sample_count);

    ev2g_system_mode_t prev = tel->mode;
    if (tel->mode == EV2G_SYS_FAULT_SAFE_OFF) {
        return false; /* Latched fault requires explicit reset */
    }

    if (tel->mode == EV2G_SYS_NORMAL && tel->filtered_mv < EV2G_SHED_ENTER_MV) {
        tel->mode = EV2G_SYS_LOW_BATTERY_SHED;
    } else if (tel->mode == EV2G_SYS_LOW_BATTERY_SHED && tel->filtered_mv >= EV2G_SHED_EXIT_MV) {
        tel->mode = EV2G_SYS_NORMAL;
    }

    return (tel->mode != prev);
}

bool ev2g_telemetry_record_fault(ev2g_telemetry_t *tel)
{
    if (tel == NULL) {
        return false;
    }

    if (tel->consecutive_faults < 255U) {
        tel->consecutive_faults++;
    }

    ev2g_system_mode_t prev = tel->mode;
    if (tel->consecutive_faults >= EV2G_MAX_CONSECUTIVE_FAULTS) {
        tel->mode = EV2G_SYS_FAULT_SAFE_OFF;
    }
    return (tel->mode != prev);
}

void ev2g_telemetry_reset_fault(ev2g_telemetry_t *tel)
{
    if (tel == NULL) {
        return;
    }
    tel->consecutive_faults = 0U;
    if (tel->mode == EV2G_SYS_FAULT_SAFE_OFF) {
        tel->mode = (tel->sample_count > 0U && tel->filtered_mv < EV2G_SHED_ENTER_MV)
                        ? EV2G_SYS_LOW_BATTERY_SHED
                        : EV2G_SYS_NORMAL;
    }
}

const char *ev2g_system_mode_name(ev2g_system_mode_t mode)
{
    switch (mode) {
        case EV2G_SYS_NORMAL:
            return "NORMAL";
        case EV2G_SYS_LOW_BATTERY_SHED:
            return "LOW_BATTERY_SHED";
        case EV2G_SYS_FAULT_SAFE_OFF:
            return "FAULT_SAFE_OFF";
        default:
            return "UNKNOWN";
    }
}
