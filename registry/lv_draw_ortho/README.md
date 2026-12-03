# lv_draw_ortho — ESPHome upstream integration candidate

This branch is an experimental, independent ESP-IDF component extracted from
the previously compiled ESPHome PR #23340 at b6dd6cdef3412e8133ca6f7e0be50ae45fda943a.
It is not the published 0.2.0 package and is not an Espressif-maintained component.

The renderer and PPA safety fixes from that PR remain here: fallible initialization,
bounded worker joins, atomic completion counters and panic on unresolved DMA
ownership. No camera/video window helper or native MIPI DSI integration is included.
The code is MIT licensed. ESP32-P4, LVGL 9.5/9.6, IDF 5.5–6.1.
This exact independently built candidate still needs CI and hardware validation.
The consuming ESPHome PR pins this Git revision; no moving branch or registry
upload is required. The regular external component and registry release on main
are unchanged.

## v0.3 low-memory policy (release candidate)

Before `lv_draw_ortho_init()`, select a boot-time policy:

```c
if (!lv_draw_ortho_configure(1, 2, 32768, 4096) || !lv_draw_ortho_init()) {
    /* Keep the application on its existing LVGL rendering path. */
}
```

The arguments are maximum allocated blocks, pipeline tiles, minimum pixels per paired draw and minimum pixels per hardware fill. Without an explicit policy, legacy defaults remain. The function refuses changes after initialization. The standalone candidate retains the safety contracts of the earlier dependency; the [experimental hardware report](https://github.com/youkorr/ppa-alternative-/blob/3e528001eb67905eaf27e8c0a17d2446690aa27d/docs/validation/ortho-v0.3-waveshare-2026-12-03.md) is not direct validation of this release candidate or its copy path.
