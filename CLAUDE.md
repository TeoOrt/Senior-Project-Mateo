# EP Electric EV2G — Agent Instructions

## Isolated Component Boundaries (Enforced by Hooks & CI)
- `components/ev2g_core/`: Pure C11 domain (battery SOC, telemetry filter, relays, interlocks, events, transport arbiter). **Zero ESP-IDF headers, zero `float`/`double`.**
- `components/ev2g_protocol/`: Pure C11 shared wire protocol (unified WS/BLE commands + upward telemetry push frames + HTTP fallback). **Zero ESP-IDF headers.**
- `components/ev2g_transport_wifi/`: Isolated Wi-Fi SoftAP + WebSocket server (`/ws`) + upward async WS broadcast. **Cannot include BLE headers.**
- `components/ev2g_transport_ble/`: Isolated NimBLE GATT server + upward BLE Notify streaming. **Cannot include Wi-Fi/HTTP headers.**
- `lib/ev2g_rt/`: Common embedded threading runtime (Active Object actors, bounded MPSC queues with backpressure, latest-wins snapshot bus). **Raw `xTaskCreate` is banned outside `lib/ev2g_rt/src/ev2g_rt_os_freertos.c`.**
- `main/`: Top-level composition only (`board_pins.h`, `esp32_hal.c`, `telemetry_task.c`, `app_main.c`).
- `web/`: Standalone HTML/CSS/JS connecting over WebSockets (`ws://<host>/ws`) with live upward telemetry streaming.
- `test/` & `sim/`: Fake-HAL host tests (`make test-host`) and interactive simulator (`make sim`).

## Non-Negotiable Hardware Invariants
- Never touch `GPIO.out` directly; always go through `ev2g_hal_t` / `driver/gpio.h`.
- All relay pins (`GPIO 5, 18, 19`) and status LED (`GPIO 2`) MUST boot into a safe `LOW` (OFF) state.
- Never use `ADC2` channels while Wi-Fi SoftAP is active (keep sensors on `ADC1`).
- At boot, both Wi-Fi WS and BLE listen (`SELECTING`); first client locks the active protocol via `ev2g_transport_claim()`, powers down the unused radio, and receives continuous upward telemetry pushes.

## Verification Commands
- Host tests (ASan + UBSan): `make test-host`
- Anti-slop & component isolation check: `bash .claude/hooks/anti-slop.sh --all` (or `powershell -File .claude/hooks/anti-slop.ps1 -All`)
- Firmware build: `idf.py set-target esp32 && idf.py build`
