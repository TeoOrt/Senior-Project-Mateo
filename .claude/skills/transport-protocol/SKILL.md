---
name: transport-protocol
description: Rules for EV2G dual-protocol startup selection (Wi-Fi SoftAP + NimBLE BLE), exclusive lock-in, and unused radio shutdown. Loaded automatically by route-by-path hook.
disable-model-invocation: true
---

# Transport Selection & Radio Lock-In Rules

- **Startup selection window:** On boot, `ev2g_transport_init()` starts both Wi-Fi SoftAP and NimBLE BLE (`EV2G_TRANSPORT_SELECTING`) with software 2.4 GHz coexistence (`CONFIG_ESP_COEX_SW_COEXIST_ENABLE=y`).
- **First connection locks until reboot:** The first client to connect or send a command on either Wi-Fi or BLE calls `ev2g_transport_claim()`. The arbiter locks to that protocol and powers down the unused radio via `ev2g_transport_hal_t.stop()` to free RAM and eliminate 2.4 GHz RF contention.
- **No duplicated business logic:** Both `ev2g_http.c` (Wi-Fi) and `ev2g_ble_proto.c` (BLE) must execute commands through the exact same `ev2g_controller_t` so safety interlocks and event logs behave identically on both transports.
- **Cross-transport rejection:** Once locked, any request from the non-locked transport must fail closed (`EV2G_ERR_TRANSPORT_LOCKED` / HTTP `403`).
- **Test both directions on host:** Any transport change must pass both `test_transport_lock_wifi_shuts_down_ble` and `test_transport_lock_ble_shuts_down_wifi_and_runs_commands` in `test/test_ev2g.c`.
