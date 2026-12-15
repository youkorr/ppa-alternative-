/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 youkorr
 * Part of ppa-alternative: https://github.com/youkorr/ppa-alternative-
 *
 * An M5Stack Tab5 (720x1280 portrait panel) shown in landscape as ESPHome's
 * rotation: 270 shows it, drawn by lv_draw_ortho on LVGL master: LVGL draws in the panel's
 * own orientation, the PPA turns the tiles into the panel's frame buffers,
 * and nothing turns the frame afterwards. Two frame buffers, the panel's own
 * (DIRECT mode); a frame is shown by switching to it.
 *
 * Two scenes take turns every 20 seconds, and every 5 seconds the serial log
 * says which one is showing, how many frames reached the panel and what
 * lv_draw_ortho did:
 *   interface    cards, labels and a spinner: what a dashboard redraws
 *   full screen  the whole screen redrawn every frame: the worst case, and
 *                the figure comparable with other measurements of rotation
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "esp_err.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "lv_draw_ortho.h"
#include "lv_draw_ortho_ppa.h"
#include "tab5_lcd.h"

/* ESPHome's rotation: 270, the Tab5's landscape. ESPHome counts clockwise and
 * LVGL counter-clockwise, so it is LVGL's 90 -- the same conversion as
 * lvgl_ortho's lv_rotation() in components/lvgl_ortho. */
#define ROTATION LV_DISPLAY_ROTATION_90
#define FRAME_BUFFERS 2
#define SCENE_MS 20000
#define REPORT_MS 5000

static const char *TAG = "tab5_master";
static esp_lcd_panel_handle_t s_panel;
static lv_display_t *s_disp;
static volatile bool s_showing;
static uint32_t s_frames;
static bool s_full;
static lv_obj_t *s_status;

static uint32_t tick_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* The panel has switched to the frame LVGL handed over: the one it showed
 * before is free for the next frame. */
static bool on_frame_buf_complete(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t *edata, void *ctx)
{
    (void)panel;
    (void)edata;
    (void)ctx;
    if (s_showing) {
        s_showing = false;
        lv_display_flush_ready(s_disp);
    }
    return false;
}

/* DIRECT mode into the panel's own buffers: every area is already where it
 * belongs, and the last one of a frame shows it. */
static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)area;
    if (!lv_display_flush_is_last(disp)) {
        lv_display_flush_ready(disp);
        return;
    }
    s_frames++;
    s_showing = true;
    if (esp_lcd_panel_draw_bitmap(s_panel, 0, 0, TAB5_LCD_H_RES, TAB5_LCD_V_RES, px_map) != ESP_OK) {
        s_showing = false;
        lv_display_flush_ready(disp);
    }
}

/* The full-screen scene: the whole screen asked for again every frame. */
static void redraw_all_cb(lv_timer_t *timer)
{
    (void)timer;
    if (s_full) {
        lv_obj_invalidate(lv_screen_active());
    }
}

static void scene_cb(lv_timer_t *timer)
{
    (void)timer;
    s_full = !s_full;
    ESP_LOGI(TAG, "scene: %s", s_full ? "full screen" : "interface");
}

static void report_cb(lv_timer_t *timer)
{
    (void)timer;
    static lv_draw_ortho_stats_t prev;
    static uint32_t last_frames, last_ms;
    const uint32_t now = tick_ms();
    const lv_draw_ortho_stats_t *st = lv_draw_ortho_get_stats();
    const uint32_t ms = now - last_ms;
    const uint32_t frames = s_frames - last_frames;
    const uint32_t fps10 = ms ? frames * 10000u / ms : 0;
    ESP_LOGI(TAG, "%s: %" PRIu32 ".%" PRIu32 " fps | %" PRIu32 " tiles (%" PRIu32 " on core 1), %" PRIu32
             " batches, %" PRIu64 " KiB turned by the PPA, %" PRIu32 " waits for it (%" PRIu64 " ms), %" PRIu32
             " fills by the PPA, %" PRIu32 " refused%s",
             s_full ? "full screen" : "interface", fps10 / 10, fps10 % 10, st->tiles - prev.tiles,
             st->tiles_other_core - prev.tiles_other_core, st->batches - prev.batches,
             (st->bytes_handed - prev.bytes_handed) / 1024, st->waits - prev.waits,
             (st->wait_us - prev.wait_us) / 1000, st->fills_handed - prev.fills_handed,
             st->tasks_refused - prev.tasks_refused, st->turner_failed ? ", PPA FAILED: the CPU turns" : "");
    char text[96];
    snprintf(text, sizeof(text), "LVGL %d.%d.%d  -  %s  -  %" PRIu32 ".%" PRIu32 " fps", lv_version_major(),
             lv_version_minor(), lv_version_patch(), s_full ? "full screen" : "interface", fps10 / 10, fps10 % 10);
    lv_label_set_text(s_status, text);
    prev = *st;
    last_frames = s_frames;
    last_ms = now;
}

static void build_ui(void)
{
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x10151c), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(0x24425f), 0);
    lv_obj_set_style_bg_grad_dir(scr, LV_GRAD_DIR_VER, 0);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "lv_draw_ortho on LVGL master");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);

    s_status = lv_label_create(scr);
    lv_label_set_text(s_status, "measuring...");
    lv_obj_set_style_text_color(s_status, lv_color_hex(0xc8d4e0), 0);
    lv_obj_align(s_status, LV_ALIGN_TOP_MID, 0, 80);

    static const char *names[] = {"Salon", "Cuisine", "Chambre", "Bureau", "Jardin", "Garage"};
    for (int i = 0; i < 6; i++) {
        lv_obj_t *card = lv_obj_create(scr);
        lv_obj_set_size(card, 260, 170);
        lv_obj_set_pos(card, 60 + (i % 3) * 300, 150 + (i / 3) * 200);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x203048 + i * 0x020300), 0);
        lv_obj_set_style_radius(card, 18, 0);
        lv_obj_set_style_border_width(card, 2, 0);
        lv_obj_set_style_shadow_width(card, 24, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_40, 0);
        lv_obj_t *label = lv_label_create(card);
        lv_label_set_text(label, names[i]);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_28, 0);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_t *arc = lv_arc_create(card);
        lv_obj_set_size(arc, 90, 90);
        lv_arc_set_value(arc, 15 + i * 14);
        lv_obj_align(arc, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    }

    lv_obj_t *spinner = lv_spinner_create(scr);
    lv_obj_set_size(spinner, 120, 120);
    lv_obj_align(spinner, LV_ALIGN_BOTTOM_RIGHT, -40, -20);

    lv_timer_create(redraw_all_cb, 1, NULL);
    lv_timer_create(scene_cb, SCENE_MS, NULL);
    lv_timer_create(report_cb, REPORT_MS, NULL);
}

static void lvgl_task(void *arg)
{
    (void)arg;
    lv_init();
    lv_tick_set_cb(tick_ms);
    ESP_LOGI(TAG, "LVGL %d.%d.%d, lv_draw_ortho from registry/lv_draw_ortho", lv_version_major(),
             lv_version_minor(), lv_version_patch());

    ESP_ERROR_CHECK(tab5_lcd_init(FRAME_BUFFERS, &s_panel));
    const esp_lcd_dpi_panel_event_callbacks_t cbs = {.on_frame_buf_complete = on_frame_buf_complete};
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_register_event_callbacks(s_panel, &cbs, NULL));
    void *fb[FRAME_BUFFERS];
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_get_frame_buffer(s_panel, FRAME_BUFFERS, &fb[0], &fb[1]));

    /* The display keeps the panel's size; LVGL swaps the logical resolution. */
    s_disp = lv_display_create(TAB5_LCD_H_RES, TAB5_LCD_V_RES);
    lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(s_disp, fb[0], fb[1], TAB5_LCD_H_RES * TAB5_LCD_V_RES * 2,
                           LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(s_disp, flush_cb);

    /* lv_draw_ortho, created after LVGL's own units so it is the main one:
     * the PPA as its turner, LVGL's copies between the two frame buffers,
     * and the second core. */
    if (!lv_draw_ortho_configure(1, 2, 32768, 4096) || !lv_draw_ortho_init()) {
        ESP_LOGE(TAG, "lv_draw_ortho: configuration or initialization failed");
        abort();
    }
    if (lv_draw_ortho_ppa_init() == ESP_OK) {
        lv_draw_ortho_ppa_use_tiles(true);
    } else {
        ESP_LOGW(TAG, "no PPA client: the CPU turns the tiles");
    }
    lv_display_set_rotation(s_disp, ROTATION);
    lv_display_set_matrix_rotation(s_disp, true);
    if (!lv_draw_ortho_take_sync(s_disp)) {
        ESP_LOGW(TAG, "LVGL keeps the frame buffers in step itself");
    }
    if (!lv_draw_ortho_set_cores(2)) {
        ESP_LOGW(TAG, "one core paints the tiles");
    }

    build_ui();
    for (;;) {
        const uint32_t ms = lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(LV_CLAMP(1, ms, 30)));
    }
}

void app_main(void)
{
    /* LVGL and the engine on core 0; the second core paints every other tile. */
    xTaskCreatePinnedToCore(lvgl_task, "lvgl", 32 * 1024, NULL, 4, NULL, 0);
}
