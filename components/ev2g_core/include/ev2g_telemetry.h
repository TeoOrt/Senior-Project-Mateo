#ifndef EV2G_TELEMETRY_H
#define EV2G_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EV2G_FILTER_WINDOW           8U
#define EV2G_SHED_ENTER_MV           1200U
#define EV2G_SHED_EXIT_MV            1350U  /* 150 mV hysteresis prevents relay chatter */
#define EV2G_MAX_CONSECUTIVE_FAULTS  3U

typedef enum {
    EV2G_SYS_NORMAL = 0,
    EV2G_SYS_LOW_BATTERY_SHED = 1,
    EV2G_SYS_FAULT_SAFE_OFF = 2,
} ev2g_system_mode_t;

typedef struct {
    uint32_t samples_mv[EV2G_FILTER_WINDOW];
    size_t write_idx;
    size_t sample_count;
    uint32_t filtered_mv;
    uint8_t consecutive_faults;
    ev2g_system_mode_t mode;
} ev2g_telemetry_t;

void ev2g_telemetry_init(ev2g_telemetry_t *tel);

/**
 * Push a new millivolt sample into the moving-average ring buffer and advance
 * the hysteresis safety state machine. Returns true if the system mode changed.
 */
bool ev2g_telemetry_push_mv(ev2g_telemetry_t *tel, uint32_t mv);

/**
 * Record an ADC HAL read failure. After EV2G_MAX_CONSECUTIVE_FAULTS failures,
 * transitions into EV2G_SYS_FAULT_SAFE_OFF. Returns true if mode changed.
 */
bool ev2g_telemetry_record_fault(ev2g_telemetry_t *tel);

/**
 * Clear a latched FAULT_SAFE_OFF state (e.g., after operator reset or valid
 * recovery).
 */
void ev2g_telemetry_reset_fault(ev2g_telemetry_t *tel);

const char *ev2g_system_mode_name(ev2g_system_mode_t mode);

#ifdef __cplusplus
}
#endif

#endif /* EV2G_TELEMETRY_H */
