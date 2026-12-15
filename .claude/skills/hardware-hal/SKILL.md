---
name: hardware-hal
description: ESP32 hardware adapter rules for GPIO relays, strapping pins, ADC1/Wi-Fi coexistence, and FreeRTOS safety. Loaded automatically by route-by-path hook when editing main/.
disable-model-invocation: true
---

# ESP32 Hardware Adapter Rules (`main/`)

## Hard Electrical & Firmware Guardrails
- **Single pin table:** All GPIO and ADC channel numbers live exclusively in `main/board_pins.h`.
- **Safe power-on state:** `esp32_hal_init()` MUST drive all relay outputs (`GPIO 5, 18, 19`) and `GPIO 2` to `LOW` before Wi-Fi or HTTP starts.
- **Strapping pins:** `GPIO 2` and `GPIO 5` are ESP32 strapping pins; document any boot-time glitch implications and never rely on external pull-ups holding a relay active during reset.
- **ADC1 only with Wi-Fi:** Never assign sensors to `ADC2` channels while SoftAP/STA Wi-Fi is active; `ADC2` conflicts with the Wi-Fi driver.
- **No direct register toggling:** Never use `GPIO.out ^= BIT...`. Always use `gpio_set_level()` via `ev2g_hal_t`.
- **Concurrency:** `http_server.c` MUST hold its mutex around `ev2g_http_handle_route()` so concurrent client requests cannot race on relay state.
- **No business logic in `main/`:** If you are writing `if (voltage ...)` or JSON formatting in `main/`, stop—move it into `components/ev2g_core/` and test it with `fake_hal`.
