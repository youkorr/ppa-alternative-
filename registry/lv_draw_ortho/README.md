# lv_draw_ortho — v0.3.0

Independent MIT-licensed ESP-IDF component for ESP32-P4 and LVGL 9.5/9.6 (IDF 5.5–6.1). The 0.3.0 renderer is v0.3.0-rc.2's; this tree adds LVGL 10 (master) support on top of it, see below. Built on the safety-hardened standalone RC1. Fallible initialization, bounded worker joins, atomic completion counters and fail-closed unresolved DMA ownership are retained. The standalone component does not own native DSI buffers, include camera/video helpers, or require ESPHome.

## Configuration

Before initializing, optionally select the low-memory policy:

```c
if (!lv_draw_ortho_configure(1, 2, 32768, 4096) || !lv_draw_ortho_init()) {
    /* Keep the application on its existing LVGL rendering path. */
    return; /* from the application's Ortho initialization routine */
}
```

Arguments: maximum allocated blocks, pipeline tile count, minimum pixels per paired draw, minimum pixels per hardware fill. Legacy defaults apply without configuration. No live resizing; the function rejects changes after initialization. The actual allocated pool and internal-memory status are reported in stats.

Ordered local tile jobs are enabled by default; define LV_DRAW_ORTHO_COMPACT_JOBS=0 to retain the old second scan. At most 128 bytes of indices plus a count per live tile with the default 64-job batch. No added dynamic allocation. The optional LV_DRAW_ORTHO_COMPACT_GRADIENT=1 build definition enables a 4096-byte RGB565 vertical color table (plus key), only on LVGL 9.6 with LV_OS_NONE, single serialized rendering context, and complex software drawing. Other configurations leave it disabled; LVGL 9.5 and FreeRTOS-backed multi-core callers keep the normal gradient renderer. Unsupported shapes, formats and alpha fall back to LVGL. The component does not change the application's LVGL OS setting. For the synchronous mono profile the consuming application may set LV_DRAW_SW_SHADOW_CACHE_SIZE=48 consistently in its LVGL configuration; do not enable LVGL's shared shadow cache with concurrent draw contexts.

## Migration from 0.2.0

- Check the boolean return from `lv_draw_ortho_init()` and `lv_draw_ortho_take_sync()` before taking framebuffer ownership.
- The standalone package no longer ships the separate `lv_draw_ortho_video.h/.c` helper. Applications using it should stay on 0.2.0 or migrate to their own integration. Regular image rendering and the PPA tile loan API remain available.
- The low-memory policy is optional; legacy allocation defaults are preserved. No new camera or display-driver dependency is added.
- The display adapter remains responsible for buffer ownership and DMA fences. Never reuse a submitted buffer without a confirmed fence.

## LVGL 10 (master)

LVGL master has no draw tasks: each descriptor is handed to the main draw
unit and forgotten when the call returns. On it, lv_draw_ortho copies what is
drawn on a turned layer into a queue and draws the queue in runs when LVGL asks
the units to finish, so each tile is still turned once; upright layers go to
the unit created before it. Call `lv_draw_ortho_init()` after the other draw
units. Not yet on the registry: LVGL 10 is unreleased.

Measured on an M5Stack Tab5 (ILI9881C, landscape, two panel frame buffers in
DIRECT mode, PPA turner, two cores) with the same firmware built twice,
[test/tab5_lvgl_master](../../test/tab5_lvgl_master), only LVGL changing:

| scene | LVGL 9.6.0 | LVGL master d403cb9 |
|---|---|---|
| interface (cards, arcs, a spinner) | 48.2 fps | 48.2 fps |
| whole screen redrawn every frame | 12.0 fps | 12.0 fps |

Every counter matched as well: per 5 s of full screen, 1769 tiles (854 on the
second core), 61 runs, 109 800 KiB turned by the PPA, about 1 s waiting for it
-- one turn of the 1280x720 screen per frame on both. The full-screen figure
is this scene's (six cards with 24 px shadows, arcs, a gradient, all drawn by
the CPU each frame), not a ceiling of the rotation.

## Validation and performance

The 0.3.0 release's renderer source files and example are unchanged from [RC2 ea4f066](https://github.com/youkorr/ppa-alternative-/tree/ea4f066c009cacae1466cf01e1318806cb125907/registry/lv_draw_ortho). RC2 passed packaged-example builds on ESP-IDF 5.5.6 and 6.1.1 and standalone pixel comparisons on LVGL 9.5/9.6, including the compact-gradient and multi-core profiles ([CI](https://github.com/youkorr/ppa-alternative-/actions/runs/47169827705)). The LVGL 10 additions after it leave the LVGL 9 code path unchanged apart from the name of the task type.

The full ESPHome rendering pipeline, using this exact RC2 renderer, native triple-buffer presentation, PPA and the optional single-context gradient/shadow-cache profile, was tested on a Waveshare 7B on 4 December 2026 (1024x600 RGB565, rotation 180, configured CPU 360 MHz and PSRAM 200 MHz).

| Integration benchmark | Measured refreshes/s |
| --- | ---: |
| Partial dashboard | 30.09 |
| Full redraw, automatic refresh | 23.20 |
| Full redraw, explicit synchronous refresh | 29.91 |
| Return to automatic refresh | 23.18 |

Full-frame rendering averaged about 26.15 ms. The three-minute run completed all 19 samples with zero heap integrity errors; free internal heap was about 351.7 KiB and largest internal block 228 KiB. No intermediate panel row copies were reported. See [tested integration](https://github.com/youkorr/esphome/commit/5c452943066dcd2e721f08e64035bd38aaa2eb80) and [ESPHome PR #23799](https://github.com/esphome/esphome/pull/23799).

These are integration measurements, not guaranteed throughput of the standalone package on arbitrary hardware. Synchronous refresh is a benchmark/application choice, not a package-wide scheduling change. Earlier [30-minute endurance measurements](https://github.com/youkorr/ppa-alternative-/blob/3e528001eb67905eaf27e8c0a17d2446690aa27d/docs/validation/ortho-v0.3-waveshare-2026-12-03.md) use distinct experimental firmware. The standalone example has not been separately validated on hardware for this release.

Independent [Espressif evaluation of the earlier architecture](https://github.com/espressif/esp-iot-solution/pull/818#issuecomment-6905631416) measured 29.5 to 60.9 and 25.0 to 38.8 image refreshes/s, with mean CPU load falling from about 39% to 2% in that image workload. This is historical architecture evidence, not a benchmark of 0.3.0 or an endorsement by Espressif.

### CPU utilization follow-up (4 December 2026)

A second run of the same optimized native ESPHome dashboard benchmark added FreeRTOS run-time counters sampled every five seconds. The CPU mean is system-wide non-idle time averaged across both cores, including network and ESPHome activity. The renderer is configured for one serialized rendering core.

| Workload | LVGL refreshes/s | Core 0 | Core 1 | CPU mean |
| --- | ---: | ---: | ---: | ---: |
| Initial idle | 0.00 | 0.10% | 1.34% | 0.72% |
| Partial dashboard | 30.15 | 0.47% | 35.36% | 17.91% |
| Full redraw, automatic | 23.05 | 0.53% | 57.91% | 29.22% |
| Full redraw, synchronous | 29.89 | 0.43% | 74.81% | 37.62% |
| Return to automatic | 22.95 | 0.84% | 58.12% | 29.48% |
| Final idle | 0.00 | 0.17% | 1.35% | 0.76% |

CPU averages in active phases use four consecutive five-second samples ending at phase offsets 10, 15, 20 and 25 seconds; refresh rates use the first two clean 10-second windows. Initial idle uses three samples ending at 20, 25 and 30 seconds; final idle uses four samples ending at 160, 165, 170 and 175 seconds from benchmark start.

Clean windows only. Full synchronous render averaged 26.34 ms, native presentation approximately 0.142 ms, zero intermediate panel row copies and reported sync=0 KiB. Representative free SRAM 346.0 KiB (largest block 224 KiB), PSRAM 27.25 MiB. The complete 180-second CPU-instrumented run reached `COMPLETE samples=19 heap_errors=0 SRAM_delta=-800 PSRAM_delta=104`. All seven logged heap integrity checks passed; final idle returned to zero refreshes with mean CPU utilization 0.76%. Final free internal heap was 354372 bytes (346.07 KiB), largest block 229376 bytes (224 KiB), and PSRAM 28571976 bytes (27.25 MiB). The cumulative renderer counters were 47,809 tiles, 293,157 compact jobs, 45,996 gradient hits after one build, and 2,928,111 of 2,928,137 turned KiB processed by PPA (99.9991%). This is a completed short performance/CPU validation, not a long-duration endurance test.

The near-idle core 0 in this workload is useful evidence of CPU headroom, not proof of concurrent camera, audio or network throughput. These measurements apply to the complete ESPHome integration with native triple buffering, PPA and the optional single-context profile; they are not standalone-package guarantees or a matched comparison with the official Espressif adapter. Explicit synchronous refresh is an application choice, not a change to default LVGL scheduling. See [ESPHome CPU evidence](https://github.com/esphome/esphome/pull/23799) and [Espressif follow-up](https://github.com/espressif/esp-iot-solution/pull/818#issuecomment-7397016339).

## License

MIT. This is an independently maintained component, not an official Espressif component.
