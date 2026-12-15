---
name: correct
description: Turn any mistake, bug, or human review correction into a permanent deterministic guardrail down the Hardware Trust Pyramid.
---

# Correct — Hardware Trust Pyramid

A bug or review correction is NOT done until a future fresh session will be stopped automatically before repeating it.

Choose the **lowest (strongest)** layer that can catch this mistake forever:

1. **Types / HAL Signature (`ev2g_hal.h`, `ev2g_battery.h`, `ev2g_relays.h`)** — Make invalid states unrepresentable (e.g., enum relay IDs, integer millivolts instead of floats).
2. **Deterministic Check (`.claude/hooks/anti-slop.sh` & `.ps1` / Compiler `-Werror`)** — Block the anti-pattern automatically at 0 tokens (e.g., banning `GPIO.out`, `sprintf`, or ESP-IDF includes inside `ev2g_core/`).
3. **Fake-HAL Regression Test (`test/test_ev2g.c`)** — Reproduce the exact hardware/HTTP scenario against `fake_hal` so `make test-host` catches any regression in milliseconds.
4. **Scoped Skill (`.claude/skills/hardware-hal/` or `embedded-web/`)** — Only for physical bench quirks or workflows code cannot check.
5. **`CLAUDE.md`** — Absolute last resort; keep to 1 crisp line.

Implement the guardrail, prove it catches the mistake, and report the verification output.
