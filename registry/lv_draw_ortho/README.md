# lv_draw_ortho — v0.3.0-rc.2

Independent MIT-licensed ESP-IDF component for ESP32-P4 and LVGL 9.5/9.6 (IDF 5.5–6.1). Unpublished candidate. Built on the safety-hardened standalone RC1, not a copy of the experimental ESPHome renderer. Fallible initialization, bounded worker joins, atomic completion counters and fail-closed unresolved DMA ownership are retained. The standalone component does not own native DSI buffers, include camera/video helpers, or require ESPHome.

## Configuration

Before initializing, optionally select the low-memory policy:

```c
if (!lv_draw_ortho_configure(1, 2, 32768, 4096) || !lv_draw_ortho_init()) {
    /* Keep the application on its existing LVGL rendering path. */
}
```

Arguments: maximum allocated blocks, pipeline tile count, minimum pixels per paired draw, minimum pixels per hardware fill. Legacy defaults apply without configuration. No live resizing; the function rejects changes after initialization. The actual allocated pool and internal-memory status are reported in stats.

Ordered local tile jobs are enabled by default; define LV_DRAW_ORTHO_COMPACT_JOBS=0 to retain the old second scan. At most 128 bytes of indices plus a count per live tile with the default 64-job batch. No added dynamic allocation. The optional LV_DRAW_ORTHO_COMPACT_GRADIENT=1 build definition enables a 4096-byte RGB565 vertical color table (plus key), only on LVGL 9.6 with LV_OS_NONE, single serialized rendering context, and complex software drawing. Other configurations leave it disabled; LVGL 9.5 and FreeRTOS-backed multi-core callers keep the normal gradient renderer. Unsupported shapes, formats and alpha fall back to LVGL. The component does not change the application's LVGL OS setting. For the synchronous mono profile the consuming application may set LV_DRAW_SW_SHADOW_CACHE_SIZE=48 consistently in its LVGL configuration; do not enable LVGL's shared shadow cache with concurrent draw contexts.

## Validation and release boundary

See [consolidation report](https://github.com/youkorr/ppa-alternative-/blob/release/ortho-v0.3.0-rc2/docs/validation/ortho-v03-consolidation-2026-12-03.md). The selected ESPHome experimental configuration measured 27.12 FPS in a forced-full-screen dashboard on Waveshare 7B, with 342.77 KiB free SRAM and 30.20 FPS for partial updates. That firmware uses the native triple-buffer presentation path. These are **not measurements of this standalone package**. 30 FPS full-screen was not reached. The later 27.47 FPS experiment is not imported: its extra shadow cache and occlusion counters showed no useful hits, and it cost 20.48 KiB more SRAM. PSRAM pixel cache also excluded. The standalone candidate needs its own compile and pixel-comparison checks, and exact package hardware validation before stable release. No change to ESPHome PR #23340 or #23332. No claim of performance parity with Espressif's adapter.
