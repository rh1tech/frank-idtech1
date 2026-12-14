/*
 * The firmware's video API (HDMI.h) on frank-sdk's frank/video.h: HDMI (HSTX
 * or PIO), VGA or composite, whichever the build picked (FRANK_VIDEO_OUT).
 * The output pulls each 320-pixel row through a callback in its interrupt on
 * core 1, which has nothing else to do: the game keeps core 0 to itself.
 *
 * The frame buffers are in PSRAM, which the interrupt must never read: core 1
 * copies the next rows into an SRAM ring between the interrupts
 * (frank_video_run's idle), and the callback serves them from there.
 *
 * A flip and its palette are one request: core 0 hands the palette to the
 * output (shown from the next vertical blank), then asks for the buffer; at
 * that blank the vsync callback (core 1) switches the buffer, so a frame
 * meets the other's colours only if the blank falls between the two calls.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "HDMI.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "idt_mem.h"
#include "pico/stdlib.h"
#include "hardware/sync.h"
#include <string.h>

#define W FRANK_VIDEO_W
#define H FRANK_VIDEO_H

static uint8_t *volatile front;            // the buffer on screen
static uint8_t *req_buffer;                // the request: a buffer,
static bool req_palette;                   // its palette (staged in rgb)
static volatile bool req_go;               // and the go, read by core 1

static uint8_t rgb[256 * 3];               // the palette being staged
static volatile int shift_x, shift_y;

volatile uint32_t vh_late_rows;             // rows the prefetcher missed (SWD)

// The menus' 640x480 (graphics_set_ui): the rows are the game block's
// screen (src/idt_mem.c), in SRAM; the prefetcher rests meanwhile
static volatile bool ui_on;
static bool crt_ok;                         // the output has the CRT look (graphics_init)
#define UI_W 640
#define UI_H 480

#if FRANK_VIDEO_VGA_DISPHSTX
#define RING 1                               // frank-sdk keeps the ring (unused here)
#elif FRANK_VIDEO_OUT_COMPOSITE
#define RING 16                              // composite: its interrupt leaves core 1 little time
#else
#define RING 8                               // rows; the output wants one per 63.5 us
#endif
static uint8_t ring[RING][W] __attribute__((aligned(4)));
static volatile int32_t ring_row[RING];      // the source row a slot holds, or -1
static uint8_t *volatile ring_fb[RING];      // ... of this buffer
static volatile int32_t last_row = -1;       // the row the output asked for last; -1: a frame starts
static volatile uint32_t frames;

#if FRANK_VIDEO_VGA_DISPHSTX
/* VGA over DispHSTX: frank-sdk calls this from core 1's loop, ahead of the
 * scan line, and copies the row into its own SRAM ring: the PSRAM row itself
 * (or shifted into a scratch row). No prefetcher here. */
static uint8_t shifted[W] __attribute__((aligned(4)));
static const uint8_t *__not_in_flash_func(row_cb)(uint32_t row) {
    if (ui_on) return row < UI_H ? idt_mem_screen() + row * UI_W : NULL;
    uint8_t *fb = front;
    const int y = (int)row - shift_y, sx = shift_x;
    if (!fb || y < 0 || y >= H) return NULL;
    const uint8_t *src = fb + y * W;
    if (!sx) return src;
    for (int x = 0; x < W; x++) {
        const int sx0 = x - sx;
        shifted[x] = sx0 >= 0 && sx0 < W ? src[sx0] : 0;
    }
    return shifted;
}
#else
static const uint8_t *__not_in_flash_func(row_cb)(uint32_t row) {
    if (ui_on) return row < UI_H ? idt_mem_screen() + row * UI_W : NULL;
    last_row = (int32_t)row;
    uint8_t *fb = front;
    const int y = (int)row - shift_y;
    if (!fb || y < 0 || y >= H) return NULL;  // black
    const int s = row % RING;
    if (ring_row[s] == (int32_t)row && ring_fb[s] == fb) return ring[s];
    vh_late_rows++;                          // not prefetched: never PSRAM here
    return NULL;
}
#endif

static void __not_in_flash_func(fill_row)(int s, uint32_t row, uint8_t *fb) {
    const int y = (int)row - shift_y, sx = shift_x;
    uint32_t *d = (uint32_t *)ring[s];
    ring_row[s] = -1;
    __dmb();
    if (y < 0 || y >= H) {
        for (int i = 0; i < W / 4; i++) d[i] = 0;
    } else if (!sx) {
        const uint32_t *src = (const uint32_t *)(fb + y * W);
        for (int i = 0; i < W / 4; i++) d[i] = src[i];
    } else {
        // the border is index 0, black in every game's palette and the UI's
        const uint8_t *src = fb + y * W;
        uint8_t *b = ring[s];
        for (int x = 0; x < W; x++) {
            const int sx0 = x - sx;
            b[x] = sx0 >= 0 && sx0 < W ? src[sx0] : 0;
        }
    }
    ring_fb[s] = fb;
    __dmb();
    ring_row[s] = (int32_t)row;
}

static void __not_in_flash_func(vsync_cb)(void) {
    frames++;
    last_row = -1;
    if (!req_go) return;
    if (req_buffer) front = req_buffer;
    req_buffer = NULL;
    req_palette = false;
    __dmb();
    req_go = false;
}

// Core 1, between the output's interrupts: the next RING - 1 source rows into
// the ring. Past the last row the next frame's first rows follow, from the
// buffer the vsync will switch to if a flip is asked for; a request made
// after they were copied shows a few black rows at its top once.
static void __not_in_flash_func(prefetch)(void) {
    if (ui_on) return;
    const int32_t next = last_row + 1;
    uint8_t *const fb = front;
    uint8_t *const fb_next = req_go && req_buffer ? req_buffer : fb;
    for (int k = 0; k < RING - 1; k++) {
        int32_t row = next + k;
        uint8_t *b = fb;
        if (row >= H) {
            row -= H;
            b = fb_next;
        }
        if (!b) continue;
        const int s = row % RING;
        if (ring_row[s] != row || ring_fb[s] != b) fill_row(s, (uint32_t)row, b);
    }
}

static void __not_in_flash_func(core1_main)(void) {
    for (int s = 0; s < RING; s++) ring_row[s] = -1;
#if FRANK_VIDEO_VGA_DISPHSTX
    frank_video_run(NULL);      // frank-sdk fills its own ring from row_cb
#else
    frank_video_run(prefetch);  // the output's interrupt on this core
#endif
}

void graphics_init(g_out g_out) {
    (void)g_out;  // the output is the build's (FRANK_VIDEO_OUT)
    frank_video_init();
    frank_video_set_row_callback(row_cb);
    frank_video_set_vsync_callback(vsync_cb);
    extern bool frank_video_set_crt(int mode, int strength);
    crt_ok = frank_video_set_crt(FRANK_CRT_SCANLINES, 5) && frank_video_set_crt(FRANK_CRT_OFF, 5);
    frank_launch_core1(core1_main);
}

void graphics_set_res(int w, int h) {
    (void)w;
    (void)h;
}

void graphics_set_buffer(uint8_t *buffer) {
    req_go = false;
    req_buffer = NULL;
    req_palette = false;
    front = buffer;
}

void graphics_set_shift(int x, int y) {
    shift_x = x < -W + 1 ? -W + 1 : x > W - 1 ? W - 1 : x;
    shift_y = y;
}

void graphics_set_tv_pal(bool pal) {
    frank_video_set_composite_pal(pal);
}

void graphics_stage_palette(uint8_t i, uint32_t color888) {
    rgb[i * 3 + 0] = (uint8_t)(color888 >> 16);
    rgb[i * 3 + 1] = (uint8_t)(color888 >> 8);
    rgb[i * 3 + 2] = (uint8_t)color888;
}

void graphics_commit_palette(void) {
    req_palette = true;
}

void graphics_request_buffer(uint8_t *buffer) {
    // the palette first: the output shows it from the next blank, the flip
    // below happens in that same blank
    if (req_palette) frank_video_set_palette(rgb, 3);
    req_buffer = buffer;
    __dmb();
    req_go = true;
}

bool graphics_buffer_pending(void) {
    return req_go;
}

uint32_t graphics_frame_count(void) {
    return frames;
}

bool graphics_wait_vsync(void) {
    const uint32_t f = frames;
    const absolute_time_t until = make_timeout_time_ms(50);
    while (frames == f)
        if (time_reached(until)) return false;
    return true;
}

// ---- the menus' 640x480 ----

bool graphics_set_ui(bool on) {
    if (on == ui_on) return true;
    // black over the change: its frame shows the other mode's rows
    static const uint8_t black[256 * 3];
    frank_video_set_palette(black, 3);
    graphics_wait_vsync();
    if (!frank_video_set_mode(on ? UI_W : W, on ? UI_H : H)) return false;
    ui_on = on;
    for (int s = 0; s < RING; s++) ring_row[s] = -1;   // the game's rows again from scratch
    graphics_wait_vsync();
    return true;
}

bool graphics_ui(void) { return ui_on; }

void graphics_set_ui_palette(const uint8_t *rgb) { frank_video_set_palette(rgb, 3); }

// PIO HDMI's 640x480 tables: the game block past the menus' screen, only
// while the menus are shown (they set up anew each time the mode comes on)
void *frank_video_hires_memory(size_t n) {
    size_t have;
    uint8_t *p = idt_mem_spare(&have);
    return n <= have ? p : NULL;
}

// ---- the CRT look (frank-sdk, HSTX HDMI: frank_video_set_crt) ----


bool graphics_crt_available(void) { return crt_ok; }

bool graphics_set_crt(int mode, int strength) {
    if (!frank_video_set_crt(mode, strength)) return false;
    if (mode) frank_video_set_palette(rgb, 3);   // the tables from the colours shown
    return true;
}
