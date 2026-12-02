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
