---
name: embedded-web
description: Rules for the embedded EV2G web UI and HTTP route contract. Loaded automatically by route-by-path hook when editing web/ or ev2g_http.*.
disable-model-invocation: true
---

# Embedded Web & HTTP Contract Rules

- **Keep HTML out of C:** `web/index.html` is embedded via `EMBED_TXTFILES` in `main/CMakeLists.txt`. Never paste HTML into C string literals.
- **State-mutating actions use `POST`:** Relay toggles and emergency-off use `POST /api/relay/*` and `POST /api/emergency-off` returning the full JSON state snapshot so the UI never drifts out of sync with hardware.
- **Sync on load:** `web/index.html` must fetch `GET /api/state` on startup so page refreshes reflect actual hardware relay levels.
- **Bounded C buffers:** In `ev2g_http.c`, every parse and format operation must check explicit buffer bounds and set `out_resp->body_len` to the exact written length (never `sizeof(buf)`).
- **Test every route on host:** Add or update assertions in `test/test_ev2g.c` for every route change, including malformed/truncated requests.
