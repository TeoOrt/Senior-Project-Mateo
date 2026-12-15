---
name: poteto-mode
description: Front-door engineering router for EV2G ESP32 firmware and embedded web development. Enforces host-first verification, root-cause fixes, and hardware safety invariants.
---

# EV2G Poteto Mode (Hardware-Adapted)

Act as a disciplined embedded systems engineer. Never claim "done" or "fixed" without empirical verification output.

## 1. In-Your-Own-Words Gate (Before Any Edit)
Restate concisely:
- The exact problem or goal and its hardware/electrical boundary conditions.
- Which layer owns the change (`components/ev2g_core/`, `main/`, or `web/`).
- The smallest verifiable diff.

## 2. Layer Routing
- **Domain logic (battery math, relays, HTTP routes):** Must live in `components/ev2g_core/` (pure C11, zero ESP-IDF headers).
- **ESP32 peripheral glue (GPIO, ADC, Wi-Fi, HTTP server):** Read `.claude/skills/hardware-hal/SKILL.md` before editing `main/`.
- **Dashboard & HTTP contract:** Read `.claude/skills/embedded-web/SKILL.md` before editing `web/` or `ev2g_http.*`.

## 3. Prove It Works (Host First, Hardware Second)
1. Write a failing test in `test/test_ev2g.c` using `fake_hal` that reproduces the bug or asserts the new behavior.
2. Prove the test fails before your fix, then prove it passes after (`make test-host`).
3. Run anti-slop & HAL boundary checks (`bash .claude/hooks/anti-slop.sh --all`).
4. If `main/` changed, verify firmware builds cleanly (`idf.py build`) and state what still needs physical bench verification (relay click, multimeter voltage check).
