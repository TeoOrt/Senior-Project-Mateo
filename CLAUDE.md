# EP Electric EV2G — Agent Instructions

## Architecture Boundaries (Enforced by Hooks & CI)
- `components/ev2g_core/`: Pure C11 business logic (battery SOC, relays, HTTP routes). **Zero ESP-IDF headers, zero `float`/`double`.**
- `main/`: Thin ESP32 hardware adapters only (`board_pins.h`, `esp32_hal.c`, `wifi_ap.c`, `http_server.c`, `app_main.c`). No business logic.
- `web/`: Standalone HTML/CSS/JS embedded at build time via `EMBED_TXTFILES`. Never inline HTML inside `.c` files.
- `test/`: Fake-HAL host tests (`make test-host`). Every logic change MUST have a fake-HAL test that fails before the fix and passes after.

## Non-Negotiable Hardware Invariants
- Never touch `GPIO.out` directly; always go through `ev2g_hal_t` / `driver/gpio.h`.
- All relay pins (`GPIO 5, 18, 19`) and status LED (`GPIO 2`) MUST boot into a safe `LOW` (OFF) state.
- Never use `ADC2` channels while Wi-Fi SoftAP is active (keep sensors on `ADC1`).
- At boot, both Wi-Fi and BLE listen (`SELECTING`); first client locks the active protocol via `ev2g_transport_claim()` and powers down the unused radio.
- Never use `sprintf`, `strcpy`, or unbounded request parsing; always use `snprintf` with exact length checks.

## Verification Commands
- Host tests (ASan + UBSan): `make test-host`
- Anti-slop & HAL boundary check: `bash .claude/hooks/anti-slop.sh --all` (or `powershell -File .claude/hooks/anti-slop.ps1 -All`)
- Firmware build: `idf.py set-target esp32 && idf.py build`
