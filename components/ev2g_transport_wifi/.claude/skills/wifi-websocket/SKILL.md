---
name: wifi-websocket
description: Scoped rules for the isolated Wi-Fi SoftAP + WebSocket transport component (components/ev2g_transport_wifi/).
disable-model-invocation: true
---

# Wi-Fi + WebSocket Transport Rules

- **Strict isolation:** Never `#include` anything from `ev2g_transport_ble`, NimBLE, or Bluedroid inside `components/ev2g_transport_wifi/`.
- **Zero business logic here:** All commands received on `/ws` must delegate directly to `ev2g_protocol_handle_message(ctrl, EV2G_TRANSPORT_WIFI, ...)`.
- **Thread-safe async upward push:** Always broadcast live telemetry frames via `httpd_queue_work()` + heap-copied payload + `httpd_ws_send_frame_async()` so sends serialize on the httpd task without stack-lifetime UB.
- **Lock-in on connect:** Claim `EV2G_TRANSPORT_WIFI` via `ev2g_transport_claim()` on `WIFI_EVENT_AP_STACONNECTED` and WebSocket handshake.
