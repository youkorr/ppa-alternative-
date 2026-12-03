# Final cache candidate (experimental, not a release)

The validated monocore result remains available unchanged at 638d82c2a0f96efac1898ef81b4580eacd27b9de. On Waveshare 7B, with official LVGL 9.6, LV_OS_NONE and cache=48, steady full-screen 17.985 FPS, 39.954 ms system CPU/frame, 10.549 ms shadow time/frame, 355232 bytes free SRAM, 229376 largest block, 0.8 ms PPA wait/frame; partial workloads 30.20 FPS. Six heap checks passed; final idle SRAM +20 B, PSRAM -4 B, largest unchanged. Relative to the single available no-cache monocore window: +47.2% FPS, -40.1% CPU/frame, -71.1% shadow duration, -2312 B free SRAM. Historical legacy comparison is not a controlled rerun.

This branch keeps upstream LVGL unmodified. Its native shadow cache is a shared mutable object. The dual-core candidate uses a conservative guard: one stock SW worker, drain existing LVGL draw-unit work on the single dispatcher thread before Ortho dispatch, serialize shadow calls on the existing initialized font mutex, join all helper work before returning. This assumes normal LVGL single-owner dispatch and no application drawing into LVGL concurrently outside that contract. It is not a per-worker cache, does not claim complete race freedom and may serialize substantial work. The separate per-worker/short-cache-lock upstream change remains a possible later optimization if necessary. Cache-disabled paths are unchanged. Cache settings remain diagnostic only.

Run ortho-final-cache-dual.yaml, same dashboard, 3 minutes, no touch. Compare with the already measured monocore. Report shadow_lock_ms and stock_drain_ms (wall time accumulated over interval, may overlap other counters). If no benefit, retain the tested monocore. Check image correctness, CI pixel-exact, hardware stability; do not merge official PRs or publish a release based on this short experiment. Existing experimental engine is not the safety-hardened standalone release candidate. Keep safety fixes when integrating any validated optimization.

## Final hardware result and configuration decision — 2026-12-03

The dual-core short benchmark completed all six phases with six successful heap checks. Steady full-screen samples 2 and 3: 18.57 and 18.53 FPS; mean 42.715% CPU across both physical cores; 46.057 ms system CPU/frame; 36.605 ms render time; 8.2 ms PPA wait/frame. Profile windows: 372 presents, 14508 shadow calls, 4011.50 ms shadow time = 10.7836 ms/frame. The shared mutex acquisition durations were 2.6534 ms/frame for shadows and 2.0899 ms/frame for text, summed across workers (not CPU cycles). Stock drain 0.00091 ms/frame. Final idle: 332940 bytes internal heap free, 208896 largest block, heap delta +40 B SRAM and +36 B PSRAM, no integrity errors, no panel-row copies. Wi-Fi/API connected during initial idle; the runs are not identical network conditions. No raw device logs are published.

| Full-screen workload | Monocore cache 48 | Dual-core guarded cache 48 |
|---|---:|---:|
| FPS | 17.985 | 18.55 |
| System CPU/frame (ms) | 39.954 | 46.057 |
| Mean CPU (both cores) | 35.925% | 42.715% |
| Shadow call wall time/frame (ms) | 10.549 | 10.784 |
| PPA wait/frame (ms) | 0.8 | 8.2 |
| Free internal heap at final idle (B) | 355232 | 332940 |
| Largest internal free block (B) | 229376 | 208896 |
| Partial scenarios (FPS) | 30.20 | 30.20 |
| Heap integrity errors | 0 | 0 |

**Decision:** choose synchronous monocore + native shadow cache 48 as the preferred candidate configuration for this dashboard. Keep dual-core guarded cache experimental; its 3.1% FPS improvement does not compensate for 15.3% higher CPU time/frame, 22,292 B less free SRAM, and increased PPA waits. No reason to ask for further exploratory dashboard benchmarks. Preserve the proven monocore configuration at commit 638d82c2a0f96efac1898ef81b4580eacd27b9de. Do not remove dual-core, camera, or video support.

CI status checked at the dual-core commit before this report: ESPHome dev and registry workflows successful; pixel-exact workflow 47137092959 queued. Those workflow-level successes do not establish that the specific new cache pixel-exact/ESPHome fixture jobs passed. This is a hardware performance selection, not release certification. Before publishing, integrate only validated policy/optimization into the safety-hardened standalone engine and compatible ESPHome integration; preserve defaults for unrelated builds and ensure cache is not enabled with unsynchronized concurrent renderers. Pixel-exact, actual standalone build, and integration validation remain release gates. No production PR, tag or registry version changed.
