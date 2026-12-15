# Changelog

## Unreleased

* LVGL 10 (master): the unit uses the per-descriptor draw callbacks that
  replaced draw tasks. Descriptors on a turned layer are copied (with their
  text, line points and file or symbol image sources) and drawn in runs when
  LVGL asks the units to finish, so a screen is still turned once per tile;
  descriptors on upright layers go straight to the unit created before it.
  Call `lv_draw_ortho_init()` after the other draw units.
* LVGL 10 no longer widens a box shadow's bounds when it is submitted; the
  unit widens them itself, as LVGL 9 did.
* The LVGL 9.5 and 9.6 code paths are unchanged. The standalone pixel test
  gained a scene with lines, an arc, plain and rotated images, and a line, a
  triangle and a label drawn from a stack buffer that is scribbled over once
  drawn. It passes pixel-exact on 9.5.0, 9.6.0 and master d403cb9, with
  ASan and UBSan clean.
* Measured on an M5Stack Tab5 with one firmware built on LVGL 9.6.0 and on
  master: 48.2 frames per second for the interface and 12.0 for the whole
  screen redrawn every frame, on both, every counter equal. `test/tab5_lvgl_master` is that
  firmware.
* FreeRTOS with LVGL master: the second core's task no longer reads
  `LV_DRAW_THREAD_STACK_SIZE`, which LVGL 10 removed with its draw threads.

## 0.3.0

* Promote the exact RC2 renderer sources, retaining all safety and allocation contracts.
* Document the completed native ESPHome RC2 benchmark: 30.09 partial, 23.20 automatic full-screen and 29.91 synchronous full-screen refreshes/s (integration-specific).
* Preserve default LVGL scheduling and the optional single-context compact gradient.
* Migration: the separate video helper is no longer packaged; check fallible initialization and sync takeover return values.

## 0.3.0-rc.2

* Reuse the ordered tile job list prepared during the intersection pass.
* Add opt-in compact RGB565 vertical gradients for LVGL 9.6 / LV_OS_NONE.
* Keep the RC1 low-memory boot policy, legacy default pool and 128 KiB allocation block.
* Keep existing DMA, PPA and worker ownership/failure contracts intact.
* Do not import the PSRAM pixel cache, multi-shape shadow cache, additional
  occlusion pass, larger tiles, experimental timing profiles or native DSI glue.
* Add host checks compiled against the actual standalone source, not the
  external ESPHome renderer. Record native-path measurements separately.
* No stable registry upload or official PR update.

## 0.3.0-rc.1 (unpublished standalone candidate)

* Port the experimental v0.3 boot-time policy to the safety-hardened standalone candidate:
  configurable pool limit, pipeline depth, parallel work threshold and PPA fill threshold.
* Expose actual pool allocation and fill-policy counters.
* Retain fallible initialization, worker completion bounds, atomic ISR completion
  counters and fail-closed DMA timeout behaviour from the ESPHome #23340 dependency.
* Defaults retain the previous policy for existing callers. The example explicitly
  selects the measured one-block/two-tile profile.
* No native DSI ownership, camera/video helper or adapter dependency is added here.
* This port is not the exact firmware tested on 3 December 2026. Package CI and
  copy-path hardware validation are required before a stable release.

## 0.2.0

* Extend the ESP-IDF dependency range to include 6.1.1 and explicitly link
  `esp_driver_dma` on ESP-IDF 6.x.
* Build the staged registry package on ESP-IDF 5.5.6 and 6.1.1 before upload.
  Hardware validation of this package on ESP-IDF 6.1.1 is still outstanding.


* Removed `lv_draw_ortho_set_tile_width()`, `lv_draw_ortho_set_split()`,
  `lv_draw_ortho_set_split_share()` and the `splits`, `bytes_split_*`,
  `split_share` and `split_cut*` statistics. Both were measured slower on a
  Tab5 and stayed off; tiles are as wide as the area allows.

## 0.1.0

First release on the ESP Component Registry: the engine of
[ppa-alternative](https://github.com/youkorr/ppa-alternative-) (its ESPHome
component `lvgl_ortho`, and esp-iot-solution PR 818), packed on its own.

* Tiles drawn in the panel's orientation and turned by the PPA while the next
  ones are drawn, on one core or two (`lv_draw_ortho_set_cores`).
* Plain rectangles filled by the PPA.
* Big pictures turned straight into the frame buffer; those in PSRAM through
  two bands of internal RAM copied by the AXI GDMA, the bands being the first
  tile, lent while the picture is turned (`lv_draw_ortho_ppa_use_tiles`).
* Pictures that do not change turned once and kept (`lv_draw_ortho_set_image_cache`).
* LVGL's copies between frame buffers in DIRECT mode taken over
  (`lv_draw_ortho_take_sync`).
