---
name: ble-gatt
description: Scoped rules for the isolated Bluetooth NimBLE GATT transport component (components/ev2g_transport_ble/).
disable-model-invocation: true
---

# Bluetooth NimBLE GATT Transport Rules

- **Strict isolation:** Never `#include` anything from `ev2g_transport_wifi`, `esp_wifi`, or `esp_http_server` inside `components/ev2g_transport_ble/`.
- **Zero business logic here:** All GATT write payloads must delegate directly to `ev2g_protocol_handle_message(ctrl, EV2G_TRANSPORT_BLE, ...)`.
- **Upward live telemetry:** Respect `BLE_GAP_EVENT_SUBSCRIBE` (`s_notify_enabled`) and send live frames via `ble_gatts_notify_custom()` using `ble_hs_mbuf_from_flat()`.
- **Lock-in on connect:** Claim `EV2G_TRANSPORT_BLE` via `ev2g_transport_claim()` on `BLE_GAP_EVENT_CONNECT`, and resume advertising on disconnect only if BLE remains the locked transport.
