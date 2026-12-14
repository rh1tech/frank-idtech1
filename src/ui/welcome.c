/*
 * frank-idtech1 — the welcome screen (see welcome.h), in the look of DOOM:
 * hell rock, IDTECH1 lettered as the DOOM logo is, the four games' names,
 * DOOM's fire (the PlayStation version's spreading fire) burning along the
 * bottom, PRESS START blinking over it.
 *
 * The rock and the letters are drawn once into the background; each frame
 * the fire's cells spread and its strip is composed into ui_back and copied
 * in after the vertical blank.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "welcome.h"

#include <stdio.h>
#include <string.h>

#include "doomlogo.h"
#include "ui_core.h"

/* the picture's colours, in the art entries (nothing else is shown) */
#define C_ROCK (ART_BASE + 0)    /* 8 steps */
#define C_FIRE (ART_BASE + 8)    /* 37 steps: black to white */
#define FIRE_STEPS 37

#define LOGO_Y 92                /* the letters' top at the middle */
#define SUB_Y 222
#define PRESS_Y 280
#define FIRE_Y 312
#define FIRE_CELL 4              /* a cell is 4x4 pixels: DOOM's fire at 320x200 was 2x2 of 320 */
#define FIRE_W (640 / FIRE_CELL)
#define FIRE_H ((448 - FIRE_Y) / FIRE_CELL)
#define FIRE_TOP 30              /* the hottest step fed in: yellow, not white */
#define FOOT_Y 448

static const doomlogo_size_t big = {12, 92, 9, 96, 2};

/* ---- hell rock: value noise, the same for any pixel every time ---- */

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    return h ^ (h >> 16);
}

static int vnoise(int x, int y, int shift) {   /* 0..255, cells of 1 << shift px */
    const int cx = x >> shift, cy = y >> shift, m = (1 << shift) - 1;
    const int fx = (x & m) * 256 >> shift, fy = (y & m) * 256 >> shift;
    const int a = (int)(hash2(cx, cy) & 255), b = (int)(hash2(cx + 1, cy) & 255);
    const int c = (int)(hash2(cx, cy + 1) & 255), d = (int)(hash2(cx + 1, cy + 1) & 255);
    const int top = a + (b - a) * fx / 256, bot = c + (d - c) * fx / 256;
    return top + (bot - top) * fy / 256;
}

static uint8_t rock(int x, int y) {
    x >>= 1, y >>= 1;   /* the 320x240 screen's grain */
    int v = vnoise(x, y, 5) * 5 + vnoise(x + 77, y, 3) * 2 + (int)(hash2(x, y) & 255);
    v /= 8;
    const int r = vnoise(x + 31, y + 9, 4) - 128;   /* ridges: the noise folded at its middle */
    if (r > -10 && r < 10) v -= 60;
    if (v < 0) v = 0;
    return (uint8_t)(C_ROCK + (v * 8 >> 8));
}

static void palette(void) {
    theme_load_palette();
    static const uint32_t stops[] = {0x0C0604, 0x24120C, 0x3E2216, 0x5A3422};
    for (int i = 0; i < 8; i++) {
        const int pos = i * 3 * 256 / 7, k = pos >> 8, f = pos & 255;
        pal_set(C_ROCK + i, pal_mix(stops[k], stops[k + 1 < 4 ? k + 1 : k], f));
    }
    /* DOOM's fire: Fabien Sanglard's table of the PlayStation fire */
    static const uint32_t fire[FIRE_STEPS] = {
        0x070707, 0x1F0707, 0x2F0F07, 0x470F07, 0x571707, 0x671F07, 0x771F07, 0x8F2707,
        0x9F2F07, 0xAF3F07, 0xBF4707, 0xC74707, 0xDF4F07, 0xDF5707, 0xDF5707, 0xD75F07,
        0xD75F07, 0xD7670F, 0xCF6F0F, 0xCF770F, 0xCF7F0F, 0xCF8717, 0xC78717, 0xC78F17,
        0xC7971F, 0xBF9F1F, 0xBF9F1F, 0xBFA727, 0xBFA727, 0xBFAF2F, 0xB7AF2F, 0xB7B72F,
        0xB7B737, 0xCFCF6F, 0xDFDF9F, 0xEFEFC7, 0xFFFFFF,
    };
    for (int i = 0; i < FIRE_STEPS; i++) pal_set(C_FIRE + i, fire[i]);
}

/* ---- DOOM's fire ---- */

static uint8_t cells[FIRE_W * FIRE_H] UI_PSRAM_BSS;
static uint32_t rng = 0x1234567u;

static uint32_t rnd(void) {
    rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    return rng;
}

/* each cell takes the one below it, a little cooler, drifted sideways */
static void fire_step(void) {
    for (int x = 0; x < FIRE_W; x++)
        for (int y = 1; y < FIRE_H; y++) {
            const int src = y * FIRE_W + x, v = cells[src];
            if (!v) {
                cells[src - FIRE_W] = 0;
                continue;
            }
            int dst = src - FIRE_W - (int)(rnd() & 3) + 1;
            if (dst < (y - 1) * FIRE_W) dst += FIRE_W;   /* stay in the row */
            if (dst >= y * FIRE_W) dst -= FIRE_W;
            const int nv = v - (int)(rnd() & 3);
            cells[dst] = (uint8_t)(nv < 0 ? 0 : nv);
        }
}

/* the strip over the rock, into ui_back */
static void fire_draw(void) {
    for (int y = 0; y < FIRE_H * FIRE_CELL; y++) {
        const int fy = FIRE_Y + y;
        uint8_t *row = ui_back + fy * GFX_W;
        const uint8_t *bg = ui_bg + fy * GFX_W;
        const uint8_t *c = cells + (y / FIRE_CELL) * FIRE_W;
        for (int x = 0; x < GFX_W; x++) {
            const int v = c[x / FIRE_CELL];
            row[x] = v ? (uint8_t)(C_FIRE + v) : bg[x];
        }
    }
}

/* ---- text over the rock: outlined ---- */

static void outlined_center(const font_t *f, int y, const char *s, uint8_t ramp) {
    const int w = text_width(f, s, -1), x = GFX_W / 2 - w / 2;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            if (dx * dx + dy * dy <= 5 && (dx || dy)) text_draw(f, x + dx, y + dy, s, RAMP_SHADOW);
    text_draw(f, x, y, s, ramp);
}

static const uint8_t gold_rows[PIX_H] = {C_FIRE + 36, C_FIRE + 34, C_FIRE + 32, C_FIRE + 30,
                                         C_FIRE + 28, C_FIRE + 26, C_FIRE + 24};

void welcome_run(const char *board, const char *version, const char *clocks) {
    palette();
    gfx_target(ui_bg);
    for (int y = 0; y < FOOT_Y; y++)
        for (int x = 0; x < GFX_W; x++) ui_bg[y * GFX_W + x] = rock(x, y);
    gfx_fill(0, FOOT_Y, GFX_W, GFX_H - FOOT_Y, C_BAR);
    doomlogo_draw(GFX_W / 2 - doomlogo_width("IDTECH1", &big) / 2, LOGO_Y, "IDTECH1", &big);
    static const uint8_t grey_rows[PIX_H] = {RAMP_CHROME + 15, RAMP_CHROME + 15, RAMP_CHROME + 14,
                                             RAMP_CHROME + 13, RAMP_CHROME + 12, RAMP_CHROME + 11,
                                             RAMP_CHROME + 10};
    pix_draw_center(GFX_W / 2, 30, "FRANK", 4, 0, grey_rows, C_BLACK);
    outlined_center(&font_bold, SUB_Y, "DOOM  \xC2\xB7  HERETIC  \xC2\xB7  HEXEN  \xC2\xB7  STRIFE", RAMP_TEXT);
    outlined_center(&font_small, SUB_Y + 22, "id Tech 1 for the RP2350 boards", RAMP_MUTED);
    char foot[128];
    snprintf(foot, sizeof foot, "v%s  \xC2\xB7  %s  \xC2\xB7  %s  \xC2\xB7  \xC2\xA9 2024-2026 Mikhail Matveev, rh1.tech",
             version, board, clocks);
    text_level_max(9);
    text_draw_center(&font_small, GFX_W / 2, FOOT_Y + 20, foot, RAMP_CHROME);
    text_level_max(15);
    gfx_target(NULL);
    memcpy(ui_back, ui_bg, GFX_W * GFX_H);
    memset(cells, 0, sizeof cells);
    memset(cells + (FIRE_H - 1) * FIRE_W, FIRE_TOP, FIRE_W);
    ui_show(0);
    ui_present();
    ui_input_flush();

    bool done = false;
    for (int f = 0; f < 420 && !done; f++) {
        if (f < 16) ui_show(ui_ease_io(f + 1, 16));
        if (ui_input(NULL)) done = true;
        fire_step();
        fire_draw();
        /* PRESS START blinks once the fire has risen */
        const bool press = f >= 60 && (f / 32) % 2 == 0;
        gfx_target(ui_back);
        memcpy(ui_back + (PRESS_Y - 4) * GFX_W, ui_bg + (PRESS_Y - 4) * GFX_W, 30 * GFX_W);
        if (press)
            pix_draw_center(GFX_W / 2, PRESS_Y, ui_hal_kbd_hints() ? "PRESS ENTER" : "PRESS START", 3, 0,
                            gold_rows, C_BLACK);
        gfx_target(NULL);
        ui_hal_wait_vblank();
        ui_copy_rect(0, PRESS_Y - 4, GFX_W, 30);
        ui_copy_rect(0, FIRE_Y, GFX_W, FIRE_H * FIRE_CELL);
    }
    ui_fade_out(16);
}
