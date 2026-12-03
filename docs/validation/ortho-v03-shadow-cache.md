# Native LVGL shadow cache: controlled monocore experiment

Base: 5f421bf65de5068755a8f5242b8965b68684f113. Hardware: Waveshare 7B, original full benchmark dashboard, native DSI triple buffers, 33ms request cadence, 360 MHz CPU, 200 MHz PSRAM, one 131200-byte tile pool, LVGL OS NONE, one render core. Only the LVGL native cache setting differs: 0 vs 48. Run cache 48 first, compare with existing profile mono-none (one measured full-screen window), repeat cache 0 if necessary.

LVGL 9.6.0 allocates 48*48 bytes plus two int32 metadata fields for this cache. It retains one corner shape, keyed by size and radius. A 24-pixel shadow with radius 16 fits the cache. Other shapes may replace it or bypass it. It caches the blur mask, not the blending work. The native cache has shared state, so this diagnostic setting is rejected unless one Ortho core and LV_OS_NONE are selected; do not enable for dual-core, or other concurrent LVGL render contexts.

Reference full-screen profile (2026-12-03): mono-none 12.22 FPS, 66.67 ms system CPU/frame, 36.53 ms shadow wall time/frame, 357544 bytes internal heap free. Mono-FreeRTOS: 11.94 FPS, 68.38 ms system CPU/frame, 36.89 ms shadow time/frame. Dual-FreeRTOS: 15.505 FPS, 71.40 ms system CPU/frame, 38.21 ms shadow time/frame (39 calls/frame), 335232 bytes internal heap free. Profiles sum per-worker wall durations, not CPU cycles. All use 19 tiles/frame and 100% PPA rotation during steady full-screen rendering. Five heap integrity checks in the supplied dual log pass; it stops during final idle warm-up, before the final result.

Compare shadow time/frame, calls/frame, CPU/frame, FPS, heap and visible rendering. No claim of gain or release readiness until measured. CI builds both fixtures, production PRs unchanged.
