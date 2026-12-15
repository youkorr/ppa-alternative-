/*
 * SPDX-License-Identifier: MIT
 * Standalone RC2 comparison against LVGL stock, using this repository's
 * reference screen helpers. No ESPHome, fake PPA, or video implementation.
 */
#include "lvgl.h"
#include "lvgl_private.h"
#include "lv_draw_ortho.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if LVGL_VERSION_MAJOR > 9 || (LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR >= 6)
#define turn_buffer lv_draw_rotate
#else
#define turn_buffer lv_draw_sw_rotate
#endif

typedef struct {
    lv_display_t * disp;
    uint8_t * buf;     /* the whole native frame */
    uint32_t stride;
    int32_t w, h;      /* the frame's own size */
    uint8_t * render;  /* partial mode: LVGL's small buffer, else NULL */
    uint8_t * alloc;   /* what `buf` was carved out of */
} screen_t;

/* Direct mode draws into the frame itself. Partial mode hands over a small
 * buffer holding the NATIVE area (with the patch in ../patches), which is
 * copied in as it stands: no turn, which is the whole point. */
static void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px)
{
    screen_t * s = lv_display_get_user_data(disp);
    if(s->render) {
        const int32_t bpp = lv_color_format_get_size(lv_display_get_color_format(disp));
        const int32_t row = lv_area_get_width(area) * bpp;
        const uint32_t src_stride = lv_draw_buf_width_to_stride(lv_area_get_width(area),
                                                                lv_display_get_color_format(disp));
        for(int32_t y = area->y1; y <= area->y2; y++)
            memcpy(s->buf + y * s->stride + area->x1 * bpp, px + (y - area->y1) * src_stride, row);
    }
    lv_display_flush_ready(disp);
}

static uint32_t tick_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* Partial mode's band height in rows; 0 for an eighth of the screen. */
static int32_t g_partial_rows;
/* Bytes the frame buffer starts past a cache line: 0, or not a multiple of
 * 128 to keep the PPA out of it and make the CPU write it. */
static int32_t g_fb_offset;

static screen_t * make_screen(int32_t w, int32_t h, lv_color_format_t cf, lv_display_rotation_t rot, bool matrix,
                              bool partial)
{
    screen_t * ps = calloc(1, sizeof(*ps));
    screen_t s = {0};
    s.w = w;
    s.h = h;
    s.disp = lv_display_create(w, h);
    lv_display_set_color_format(s.disp, cf);
    s.stride = lv_draw_buf_width_to_stride(w, cf);
    size_t size = (size_t)s.stride * h;
    /* 128: the ESP32-P4's L2 cache line, which the PPA needs its output on. */
    s.alloc = aligned_alloc(128, (size + 127 + 128) / 128 * 128);
    s.buf = s.alloc + g_fb_offset;
    memset(s.buf, 0x5a, size);
    if(partial) {
        /* An eighth of the screen, odd on purpose so bands split unevenly. */
        size_t rsize = g_partial_rows ? (size_t)s.stride * g_partial_rows : size / 8 + 1234;
        /* On a cache line too, as a board's would be, so the PPA writes
         * partial bands -- whatever alignment malloc happens to give. */
        s.render = aligned_alloc(128, (rsize + 127) / 128 * 128);
        lv_display_set_buffers(s.disp, s.render, NULL, rsize, LV_DISPLAY_RENDER_MODE_PARTIAL);
    }
    else {
        lv_display_set_buffers_with_stride(s.disp, s.buf, NULL, size, s.stride, LV_DISPLAY_RENDER_MODE_DIRECT);
    }
    lv_display_set_flush_cb(s.disp, flush_cb);
    lv_display_set_rotation(s.disp, rot);
    if(matrix) lv_display_set_matrix_rotation(s.disp, true);
    *ps = s;
    lv_display_set_user_data(s.disp, ps);
    return ps;
}

static void drop_screen(screen_t * s)
{
    lv_display_delete(s->disp);
    free(s->alloc);
    free(s->render);
    free(s);
}

static uint8_t * reference_cut(int32_t nw, int32_t nh, lv_color_format_t cf, lv_display_rotation_t rot,
                               void (*build)(lv_obj_t *), int32_t rows)
{
    const bool swap = rot == LV_DISPLAY_ROTATION_90 || rot == LV_DISPLAY_ROTATION_270;
    g_partial_rows = rows;
    screen_t * up = make_screen(swap ? nh : nw, swap ? nw : nh, cf, LV_DISPLAY_ROTATION_0, false, rows > 0);
    g_partial_rows = 0;
    lv_display_set_default(up->disp);
    build(lv_display_get_screen_active(up->disp));
    lv_refr_now(up->disp);
    const uint32_t nstride = lv_draw_buf_width_to_stride(nw, cf);
    uint8_t * want = malloc((size_t)nstride * nh);
    if(rot == LV_DISPLAY_ROTATION_0) memcpy(want, up->buf, (size_t)nstride * nh);
    else turn_buffer(up->buf, want, up->w, up->h, up->stride, nstride, rot, cf);
    drop_screen(up);
    return want;
}

static uint8_t * reference(int32_t nw, int32_t nh, lv_color_format_t cf, lv_display_rotation_t rot,
                           void (*build)(lv_obj_t *))
{
    return reference_cut(nw, nh, cf, rot, build, 0);
}


static uint32_t color = 0x123456;
static bool opaque = true;
static bool vertical = true;
static bool gradient_only = false;
static bool extras = false;

/* A 24x16 RGB565 picture held in memory, an image source LVGL keeps a pointer to. */
static uint16_t picture_px[24 * 16];
static const lv_image_dsc_t picture = {
    .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565, .w = 24, .h = 16, .stride = 24 * 2},
    .data_size = sizeof(picture_px),
    .data = (const uint8_t *)picture_px,
};

/* Drawn by hand, from this stack frame. LVGL 10 says nothing handed to a draw
 * call is used once it returns, and a unit that keeps descriptors for later
 * has to copy what they point to: the points and the text are scribbled over
 * after each call, so one that kept the pointers would draw garbage. */
static void draw_by_hand(lv_event_t * e)
{
    lv_layer_t * layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(lv_event_get_current_target(e), &c);

    lv_point_precise_t pts[4] = {{c.x1 + 4, c.y1 + 4}, {c.x1 + 30, c.y1 + 26}, {c.x1 + 12, c.y1 + 44}, {c.x1 + 46, c.y1 + 52}};
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.points = pts;
    line.point_cnt = 4;
    line.width = 4;
    line.round_start = 1;
    line.round_end = 1;
    line.color = lv_color_hex(0xff8040);
    lv_draw_line(layer, &line);

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.p[0].x = c.x1 + 50;
    tri.p[0].y = c.y1 + 6;
    tri.p[1].x = c.x1 + 74;
    tri.p[1].y = c.y1 + 40;
    tri.p[2].x = c.x1 + 52;
    tri.p[2].y = c.y1 + 50;
    tri.color = lv_color_hex(0x40c080);
    lv_draw_triangle(layer, &tri);

    char text[32];
    lv_snprintf(text, sizeof(text), "%s", "copy me");
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.text = text;
#if LVGL_VERSION_MAJOR < 10
    label.text_local = 1;
#endif
    label.color = lv_color_hex(0xffffff);
    lv_area_t a = {c.x1 + 2, c.y1 + 54, c.x2 - 2, c.y1 + 72};
    lv_draw_label(layer, &label, &a);

#if LVGL_VERSION_MAJOR >= 10
    memset(pts, 0x55, sizeof(pts));
    memset(text, 'X', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';
#endif
}

static void build(lv_obj_t * scr)
{
    lv_obj_set_style_bg_opa(scr, opaque ? LV_OPA_COVER : LV_OPA_80, 0);
    lv_obj_set_style_bg_color(scr, lv_color_hex(color), 0);
    lv_obj_set_style_bg_grad_color(scr, lv_color_hex(0x89abcd), 0);
    lv_obj_set_style_bg_grad_dir(scr, vertical ? LV_GRAD_DIR_VER : LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(scr, 0, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    if(gradient_only) return;
    for(int i = 0; i < 4; i++) {
        lv_obj_t * card = lv_obj_create(scr);
        lv_obj_set_size(card, 83, 67);
        lv_obj_set_pos(card, 13 + (i % 2) * 92, 12 + (i / 2) * 89);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x203048 + i * 0x020300), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(card, 12, 0);
        lv_obj_set_style_border_width(card, 2, 0);
        lv_obj_set_style_shadow_width(card, 18, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_40, 0);
        lv_obj_t * label = lv_label_create(card);
        lv_label_set_text(label, "Ortho");
        lv_obj_center(label);
    }
    if(!extras) return;
    for(int i = 0; i < 24 * 16; i++) picture_px[i] = (uint16_t)((i * 2654435761u) >> 16);

    static const lv_point_precise_t zigzag[] = {{0, 0}, {20, 14}, {40, 0}, {60, 14}};
    lv_obj_t * l = lv_line_create(scr);
    lv_line_set_points(l, zigzag, 4);
    lv_obj_set_pos(l, 8, 176);
    lv_obj_set_style_line_width(l, 3, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(0xe0e040), 0);

    lv_obj_t * arc = lv_arc_create(scr);
    lv_obj_set_size(arc, 56, 56);
    lv_obj_set_pos(arc, 76, 172);
    lv_arc_set_value(arc, 60);

    lv_obj_t * img = lv_image_create(scr);
    lv_image_set_src(img, &picture);
    lv_obj_set_pos(img, 140, 176);

    lv_obj_t * turned = lv_image_create(scr);
    lv_image_set_src(turned, &picture);
    lv_obj_set_pos(turned, 140, 206);
    lv_image_set_rotation(turned, 300);
    lv_image_set_scale(turned, 384);

    lv_obj_t * sym = lv_image_create(scr);
    lv_image_set_src(sym, LV_SYMBOL_OK);
    lv_obj_set_pos(sym, 176, 178);

    lv_obj_t * hand = lv_obj_create(scr);
    lv_obj_remove_style_all(hand);
    lv_obj_set_size(hand, 80, 76);
    lv_obj_set_pos(hand, 166, 2);
    lv_obj_add_event_cb(hand, draw_by_hand, LV_EVENT_DRAW_MAIN, NULL);
}

static int check(lv_display_rotation_t rot, lv_color_format_t cf, bool batch)
{
    /* A 257x249 RGB565 scene fits in a single 128 KiB tile when
     * no PPA is installed. Exercise cache reuse separately on a larger
     * pure gradient, without changing the existing dashboard cases. */
    const int32_t nw = gradient_only ? 337 : 257, nh = 249;
    uint8_t * want = reference(nw, nh, cf, rot, build);
    screen_t * nat = make_screen(nw, nh, cf, rot, true, false);
    lv_display_set_default(nat->disp);
    build(lv_display_get_screen_active(nat->disp));
    lv_draw_ortho_set_batching(batch);
    lv_draw_ortho_reset_stats();
    lv_refr_now(nat->disp);
    const lv_draw_ortho_stats_t * st = lv_draw_ortho_get_stats();
    const unsigned px = lv_color_format_get_size(cf);
    unsigned bad = 0;
    for(int32_t y = 0; y < nh; y++)
        for(int32_t x = 0; x < nw; x++)
            if(memcmp(nat->buf + y * nat->stride + x * px,
                      want + y * nat->stride + x * px, cf == LV_COLOR_FORMAT_XRGB8888 ? 3 : px))
                bad++;
    printf("rotation=%d cf=%d batch=%d differences=%u tiles=%u compact=%u/%u gradient=%u/%u\n",
           rot, cf, batch, bad, st->tiles, st->compact_job_used, st->compact_job_tests,
           st->compact_grad_hits, st->compact_grad_builds);
    int fail = bad != 0 || st->tiles == 0;
#if LV_DRAW_ORTHO_COMPACT_JOBS
    fail |= st->compact_job_used == 0 || st->compact_job_used > st->compact_job_tests;
#endif
#if LV_DRAW_ORTHO_COMPACT_GRADIENT
    if(cf == LV_COLOR_FORMAT_RGB565 && opaque && vertical && batch) {
        fail |= st->compact_grad_pixels == 0;
        fail |= st->compact_grad_hits + st->compact_grad_builds == 0;
        if(gradient_only) {
            /* This fixture exceeds the full tile, even without PPA.
             * Require a fresh build and subsequent reuse, not merely
             * a pixel comparison that never exercised the cache. */
            fail |= st->tiles < 2 || st->compact_grad_hits == 0 || st->compact_grad_builds == 0;
        }
    }
    else if(cf != LV_COLOR_FORMAT_RGB565 || !opaque || !vertical)
        fail |= st->compact_grad_pixels != 0;
#endif
    drop_screen(nat);
    free(want);
    return fail;
}

int main(int argc, char ** argv)
{
    lv_init();
    lv_tick_set_cb(tick_ms);
    if(!lv_draw_ortho_configure(1, 2, 32768, 4096) || !lv_draw_ortho_init()) return 1;
    const bool dual = argc > 1 && strcmp(argv[1], "--cores") == 0;
    if(dual && !lv_draw_ortho_set_cores(2)) return 1;
    int fail = 0;
    for(int rot = LV_DISPLAY_ROTATION_90; rot <= LV_DISPLAY_ROTATION_270; rot++) {
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        color ^= 0x557799;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_XRGB8888, true);
        opaque = false;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        opaque = true;
        vertical = false;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        vertical = true;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, false);
    }
    extras = true;
    for(int rot = LV_DISPLAY_ROTATION_90; rot <= LV_DISPLAY_ROTATION_270; rot++) {
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_XRGB8888, true);
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, false);
    }
    extras = false;
    gradient_only = true;
    for(int rot = LV_DISPLAY_ROTATION_90; rot <= LV_DISPLAY_ROTATION_270; rot++) {
        color ^= 0x13579b;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
        color ^= 0x2468ac;
        fail |= check((lv_display_rotation_t)rot, LV_COLOR_FORMAT_RGB565, true);
    }
    if(dual) lv_draw_ortho_set_cores(1);
    return fail ? 1 : 0;
}
