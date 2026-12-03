# Ortho v0.3 candidate — Waveshare resource and endurance validation

Hardware run: 3 December 2026. Firmware family: ESPHome 2026.12 dev, LVGL official, ESP-IDF 6.1.1 configured in the fixtures. Waveshare 7B, ESP32-P4 rev 1.3, RGB565 1024×600, rotation 180°, 360 MHz CPU and 200 MHz PSRAM configured. Native Ortho variants use three scan-out framebuffers through ESPHome PR #23332. Stock LVGL uses the normal presentation path with three framebuffers allocated, not native Ortho ownership.

## Reproduction

Fixtures at [be80a42](https://github.com/youkorr/ppa-alternative-/tree/be80a42ec663e335868df38b0d2cf989986c6a86/yaml):

- `lvgl-stock-waveshare-final.yaml`
- `ortho-legacy-waveshare-final.yaml`
- `ortho-v03-waveshare-final.yaml`

Legacy renderer pinned in fixture to b7cffca05b3d56db7b34f9db0c6e4fa04de2f061. v0.3 measured policy: one block, 131200 bytes allocated; two 65536-byte tiles; pairing threshold 32768 pixels; PPA-fill threshold 4096 pixels; camera staging disabled. Each test requests changes every 33 ms and cycles five workloads (idle, slider, three widgets, one card, full-screen) in one-minute steps for 30 minutes. CPU is system-wide non-idle time measured using FreeRTOS runtime counters, averaged across two cores; CPU time per frame sums both cores. Memory is free capability-specific heap, not static RAM and not total physical memory. The test does not measure total PSRAM bus bandwidth.

## Matched-protocol comparison

One run per configuration. Stock and legacy values below come from the supplied final log excerpts; v0.3 from the complete 1889-line log. The firmware was built locally, so the exact build SHA and equality of any local YAML/network modifications across all three runs are not independently established. These are experimental native-presentation results, not hardware results for the current copy-only ESPHome PR #23340.

| Metric | Stock | Legacy Ortho | v0.3 |
|---|---:|---:|---:|
| Endurance windows | 180 | 180 | 180 |
| Endurance duration (ms) | 1806673 | 1802238 | 1802732 |
| Frames | 32318 | 38059 | 37901 |
| Mixed-workload FPS (including idle) | 17.89 | 21.12 | 21.02 |
| Last full-screen window CPU mean (%) | 32.28 | 37.81 | 52.74 |
| Last full-screen CPU time/frame (ms) | 83.62 | 50.16 | 72.33 |
| Final idle CPU mean, last window (%) | 0.74 | 0.78 | 1.34 |
| Final idle FPS | 0 | 0 | 0 |
| Final free internal heap (bytes) | 507528 | 222032 | 335560 |
| Minimum sampled endurance internal heap (bytes) | 506816 | 221860 | 335528 |
| Boot minimum internal heap (bytes) | 487780 | 203636 | 317344 |
| Largest free internal block (bytes) | 368640 | 96256 | 208896 |
| Free DMA-capable internal heap (bytes) | 468040 | 182544 | 296072 |
| Final free PSRAM (bytes) | 27346904 | 28568732 | 28569440 |
| Minimum sampled endurance PSRAM (bytes) | 27346904 | 28568672 | 28569372 |
| Final idle internal heap delta (bytes) | +60 | +24 | +32 |
| Final idle PSRAM delta (bytes) | -12 | +28 | +36 |
| Largest internal block delta (bytes) | 0 | 0 | 0 |
| Heap integrity errors | 0 | 0 | 0 |

v0.3 recovers **113528 bytes (110.9 KiB)** of free internal heap versus legacy (+51.1%), and the largest free block grows from 94 to 204 KiB. It leaves about 168 KiB less free internal heap than stock, but about 1.17 MiB more free PSRAM. Mixed-workload throughput is 99.6% of legacy and 17.5% above stock. The native triple-buffer backend is part of the comparison, not an isolated renderer speedup.

## v0.3 per-scene CPU profile

Aggregated from 30 measured ten-second endurance windows per scene, excluding the first window after each scene transition. FPS = total frames / elapsed time; CPU weighted by window duration; CPU time/frame weighted by frames.

| Scene | FPS | Core 0 (%) | Core 1 (%) | Mean CPU (%) | CPU ms/frame |
|---|---:|---:|---:|---:|---:|
| Idle | 0.00 | 0.22 | 1.44 | 0.83 | n/a |
| Slider | 30.20 | 0.48 | 11.98 | 6.23 | 4.12 |
| Multi | 30.20 | 0.66 | 22.41 | 11.54 | 7.64 |
| Large card | 30.20 | 17.04 | 39.62 | 28.33 | 18.76 |
| Full screen | 14.60 | 46.95 | 58.51 | 52.73 | 72.22 |

All 180 endurance windows were present, all CPU samples valid, 35 successful heap integrity checks in the complete log, no logged presentation failure or reboot during the run, and final idle returned to zero rendering. The small final heap deltas and unchanged largest block show no material leak in this run; they are not a proof of absence of leaks. Partial-animation CPU comparisons against stock/legacy cannot be calculated from the available excerpts. Full-screen CPU occupancy is **14.93 percentage points higher than legacy**, with CPU cost/frame about 44% higher, while still about 13.5% below stock per frame in those last windows. The CPU distribution differs substantially; the memory-saving policy is a trade-off, not an unconditional efficiency win.

## Release and upstream boundaries

- [Three final benchmark builds](https://github.com/youkorr/ppa-alternative-/actions/runs/47022432262) succeeded at be80a42; the broader workflow was not fully green (host mutation-test anchor and LVGL master failures).
- This run supports the low-memory candidate and native presentation, not merging the full renderer into Espressif's adapter or expanding ESPHome #23340.
- ESPHome #23340 pins a separate standalone safety-hardened candidate. Its `bool lv_draw_ortho_init()` contract, allocation-failure handling and DMA/worker lifecycle protections must be preserved when porting v0.3. The tested experimental engine exposes a different init contract; a blind revision bump would not be compatible. Exact copy-path hardware validation and fault-injection remain outstanding.
- Registry publication must follow the compatibility/safety port and regression tests; this report is evidence for an experimental candidate, not an announcement of a published stable package.

Raw logs contain local network identifiers and are intentionally not published. Only aggregate benchmark values and public source links are included.
