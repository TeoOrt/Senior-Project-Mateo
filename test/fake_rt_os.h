#ifndef EV2G_FAKE_RT_OS_H
#define EV2G_FAKE_RT_OS_H

#include "ev2g_rt_os.h"

/**
 * Deterministic single-threaded fake OS port for host testing of lib/ev2g_rt
 * under AddressSanitizer + UBSan without FreeRTOS.
 */
const ev2g_rt_os_t *ev2g_fake_rt_os(void);

#endif /* EV2G_FAKE_RT_OS_H */
