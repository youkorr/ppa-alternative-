# One versus two render cores — matched A/B

Based on overlap commit bed9b1bcaece1e520293d1eba632a80eca052183. This test-only branch forces LVGL FreeRTOS locks for both variants so the render-worker count is the only intended runtime change. The engine is unchanged. PPA remains asynchronous in both modes. The ESP32-P4 itself always has two cores; the other system tasks still execute normally.

Both YAMLs use the same ESPHome device name (so OTA/API identity can stay consistent), same dashboard, same 33 ms request cadence, same 131200-byte pool (one block, two 64 KiB tiles), native DSI PR #23332, and camera staging disabled. The logs distinguish core-ab-1 and core-ab-2. Run each for 3 minutes, no touch, same ESPHome build revision/network. Compare measured full-screen CPU time per frame and FPS, PPA wait, partial workloads, internal heap/largest block and integrity. Exclude warm-up. No 30-minute endurance is requested at this stage.

The earlier overlap result (15.66 FPS, 70.53 ms system CPU/frame, 7.7 ms PPA wait) is a reference, not a simultaneous controlled A/B. It had API reconnect failures. The new comparison should use both runs if network or build conditions differ.
