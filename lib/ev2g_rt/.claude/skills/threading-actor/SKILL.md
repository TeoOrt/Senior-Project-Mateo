---
name: threading-actor
description: Embedded concurrency rules for lib/ev2g_rt (Active Object actors, bounded MPSC queues, latest-wins snapshot bus, and edge fan-out scaling). Loaded automatically on lib/ev2g_rt/ or telemetry_task edits.
disable-model-invocation: true
---

# EV2G Threading & Concurrency Pattern (`lib/ev2g_rt/`)

## Hard Rules (Enforced by `anti-slop`)
- **Never spawn thread-per-client:** Direct `xTaskCreate` / `xTaskCreatePinnedToCore` is banned outside `lib/ev2g_rt/src/ev2g_rt_os_freertos.c`. All long-lived tasks must be modeled as `ev2g_rt_actor_t`.
- **Bounded memory only:** Queues (`EV2G_RT_QUEUE_CAPACITY = 32`) and snapshots (`EV2G_RT_SNAPSHOT_MAX_BYTES = 512`) are fixed-size and zero-`malloc` in steady state.
- **Explicit overflow policy:**
  - Control commands use `EV2G_RT_OVERFLOW_REJECT` (backpressure: reject excess bursts with `EV2G_RT_ERR_QUEUE_FULL`).
  - Telemetry uses `ev2g_rt_snapshot_t` (latest-wins: slow consumers skip stale frames instead of piling up queues).
- **Scaling to 100s/1,000s of clients:** An ESP32 supports ~10 Wi-Fi stations / ~16 lwIP sockets / ~3–9 BLE links. For hundreds or thousands of concurrent viewers, keep **1 upstream connection** from the ESP32's snapshot bus to an edge WebSocket/MQTT fan-out relay (server/Pi/cloud) that fans out to all clients.
- **Test on host first:** Every new concurrency rule must have a deterministic `fake_rt_os` test in `test/test_ev2g.c` under ASan/UBSan.
