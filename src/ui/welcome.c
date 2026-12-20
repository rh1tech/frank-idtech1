/*
 * frank-idtech1 — the welcome screen (see welcome.h), in the look of DOOM's
 * box art: Mars under a red-orange sky, a range of mountains in the haze,
 * crags framing it, dark ground in front; IDTECH1 lettered as the DOOM logo
 * is; a sandstorm blowing across.
 *
 * The landscape is made once, from value noise, into ui_bg, in 40 colours;
 * the letters and the text go over it. The storm is drawn on the screen
 * itself, only where ui_bg is still bare landscape (never over the
 * letters): clouds of dust, a noise field drifting with the wind, turn the
 * landscape's colours into their dusted copies (the next 40 entries) with
 * an ordered dither, a quarter of the rows a frame; grains of sand fly
 * across, tumbling, each put back from ui_bg where it was. In the gusts the
 * clouds thicken and the grains fly faster.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "welcome.h"

#include <stdio.h>
#include <string.h>

#include "doomlogo.h"
#include "ui_core.h"

/* the picture's colours, in the art entries */
#define C_SKY (ART_BASE + 0)       /* 16 steps, top to the horizon */
#define N_SKY 16
#define C_FAR (ART_BASE + 16)      /* 8: the far range, shadow to lit */
#define C_NEAR (ART_BASE + 24)     /* 8: the crags */
#define C_GROUND (ART_BASE + 32)   /* 8 */
#define N_SCENE 40                 /* the landscape's colours */
#define C_DUSTED (ART_BASE + 40)   /* the same 40, in a cloud of dust */
#define C_GRAIN (ART_BASE + 80)    /* 8: the grains, dim to bright */
#define RGB_DUST 0xC8844CU

#define LOGO_Y 92                  /* the letters' top at the middle */
#define SUB_Y 222
#define PRESS_Y 292
#define HORIZON 300
#define FOOT1_Y 436                /* frank-nes's: the version, the board, its clocks */
#define FOOT2_Y 456                /* and the author */
#define N_DUST 300
#define FRAMES 420

static const doomlogo_size_t big = {12, 92, 9, 96, 2};

/* ---- noise ---- */

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    return h ^ (h >> 16);
}

/* 0..255 along x, cells of `cell` pixels, smoothed; seed: another line */
static int vn1(int x, int cell, int seed) {
    const int c = x >= 0 ? x / cell : (x - cell + 1) / cell, f = (x - c * cell) * 256 / cell;
    const int a = (int)(hash2(c, seed) & 255), b = (int)(hash2(c + 1, seed) & 255);
    const int s = f * f * (768 - 2 * f) >> 16;   /* smoothstep, 0..256 */
    return a + (b - a) * s / 256;
}

static int vn2(int x, int y, int cell) {   /* 0..255, bilinear on a lattice of cells */
    const int cx = x / cell, cy = y / cell, fx = (x % cell) * 256 / cell, fy = (y % cell) * 256 / cell;
    const int a = (int)(hash2(cx, cy) & 255), b = (int)(hash2(cx + 1, cy) & 255);
    const int c = (int)(hash2(cx, cy + 1) & 255), d = (int)(hash2(cx + 1, cy + 1) & 255);
    const int top = a + (b - a) * fx / 256, bot = c + (d - c) * fx / 256;
    return top + (bot - top) * fy / 256;
}

/* ---- the landscape ---- */

/* the far range's top at x */
static int far_top(int x) {
    return HORIZON - 30 - (vn1(x, 110, 1) * 58 + vn1(x, 37, 2) * 24 + vn1(x, 11, 3) * 8) / 256;
}

/* the crags' top: two masses rising to the screen's sides, jagged */
static int near_top(int x) {
    const int l = x < 230 ? (230 - x) * 256 / 230 : 0, r = x > 420 ? (x - 420) * 256 / 220 : 0;
    int m = l > r ? l : r;   /* 0..256 */
    m = m * m / 256;
    const int jag = (vn1(x, 17, 4) * 40 + vn1(x, 6, 5) * 14) / 256;
    return 405 - m * 290 / 256 - (m > 8 ? jag : jag / 4);
}

static int ground_top(int x) { return 392 + vn1(x, 60, 6) * 14 / 256; }

static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static uint8_t clampi(int v, int n) { return (uint8_t)(v < 0 ? 0 : v >= n ? n - 1 : v); }

static void landscape(uint8_t *px) {
    for (int x = 0; x < GFX_W; x++) {
        const int ft = far_top(x), nt = near_top(x), gt = ground_top(x);
        const int fslope = far_top(x + 3) - far_top(x - 3), nslope = near_top(x + 2) - near_top(x - 2);
        for (int y = 0; y < GFX_H; y++) {
            const int b = bayer[y & 3][x & 3];
            uint8_t c;
            if (y >= gt) {   /* the ground: rubble, darker to the front */
                const int n = vn2(x, y, 9) + (int)(hash2(x, y) & 63);
                c = (uint8_t)(C_GROUND + clampi((n * 6 / 320) + 2 - (y - gt) / 40 + (b > 9), 8));
            } else if (y >= nt) {   /* the crags: dark, strata, the left faces lit */
                const int strata = vn1(y, 7, x / 23) / 64;
                int s = 1 + strata + (vn2(x, y, 5) > 170);
                if (y - nt < 3 && nslope > 0) s += 3;   /* the lit rim */
                c = (uint8_t)(C_NEAR + clampi(s, 8));
            } else if (y >= ft) {   /* the far range: hazy, lighter at the top, the sunlit slopes */
                int s = 6 - (y - ft) * 5 / (HORIZON + 40 - ft + 1) + (fslope > 0 ? 1 : -1);
                s += (vn2(x, y, 6) - 128) / 96 + (b > 11) - (b < 4);
                c = (uint8_t)(C_FAR + clampi(s, 8));
            } else {   /* the sky: dark red above, glowing at the horizon, dithered */
                const int v = y * (N_SKY - 1) * 16 / HORIZON + b + (vn2(x, y, 40) - 128) / 16;
                c = (uint8_t)(C_SKY + clampi(v / 16, N_SKY));
            }
            px[y * GFX_W + x] = c;
        }
    }
}

static void ramp(int base, int n, const uint32_t *stops, int nstops) {
    for (int i = 0; i < n; i++) {
        const int pos = i * (nstops - 1) * 256 / (n - 1), k = pos >> 8, f = pos & 255;
        pal_set(base + i, pal_mix(stops[k], stops[k + 1 < nstops ? k + 1 : k], f));
    }
}

static void palette(void) {
    theme_load_palette();
    static const uint32_t sky[] = {0x160403, 0x3C0A06, 0x7A1C0A, 0xC24414, 0xF08428, 0xFFB850};
    ramp(C_SKY, N_SKY, sky, 6);
    static const uint32_t far[] = {0x5A1C0E, 0x8E3818, 0xC2602C, 0xE08A48};
    ramp(C_FAR, 8, far, 4);
    static const uint32_t near[] = {0x140604, 0x341008, 0x5A2210, 0xA4502A};
    ramp(C_NEAR, 8, near, 4);
    static const uint32_t ground[] = {0x0C0403, 0x2A0E06, 0x4E200E, 0x743818};
    ramp(C_GROUND, 8, ground, 4);
    for (int i = 0; i < N_SCENE; i++) pal_set(C_DUSTED + i, pal_mix(pal_master[ART_BASE + i], RGB_DUST, 140));
    static const uint32_t grain[] = {0x9A5A30, 0xC88450, 0xF0B478, 0xFFE4BC};
    ramp(C_GRAIN, 8, grain, 4);
}

/* ---- the sandstorm ---- */

/* bare landscape at p: its colour index, else -1 (the letters, the text) */
static int scene_at(int p) {
    const int c = ui_bg[p] - ART_BASE;
    return c >= 0 && c < N_SCENE ? c : -1;
}

/* the clouds: a quarter of the rows (phase), drifted by `drift` pixels,
 * as thick as `thick` (0..256) */
static void clouds_step(uint8_t *fb, int phase, int drift, int thick) {
    const int thresh = 200 - thick * 120 / 256;   /* lower: more cloud */
    for (int y = phase; y < GFX_H; y += 4) {
        const uint8_t *b4 = bayer[y & 3];
        int d = 0;
        for (int x = 0; x < GFX_W; x++) {
            /* two scales of noise, the big one slower; denser near the ground (a pair of pixels a sample) */
            if (!(x & 1))
                d = (vn2(x + drift, y + 1000, 64) * 2 + vn2(x + drift * 2, y + 2000, 23)) / 3 + y / 12 - 20;
            const int p = y * GFX_W + x, c = scene_at(p);
            if (c < 0) continue;
            fb[p] = (uint8_t)((d + b4[x & 3] * 6 > thresh ? C_DUSTED : ART_BASE) + c);
        }
    }
}

typedef struct {
    int32_t x;        /* 1/256 px */
    int16_t y0;       /* the line it tumbles about */
    uint8_t speed;    /* px a frame at a calm, 2..11 */
    uint8_t phase;    /* of its tumble */
    int16_t ox, oy;   /* drawn last: -1 none */
    uint8_t olen;
} grain_t;

static grain_t dust[N_DUST];
static uint32_t rng = 0x1234567u;

static uint32_t rnd(void) {
    rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    return rng;
}

static void grain_new(grain_t *g, bool anywhere) {
    g->speed = (uint8_t)(2 + rnd() % 10);
    g->x = (int32_t)((anywhere ? rnd() % GFX_W : GFX_W + rnd() % 60) << 8);
    g->y0 = (int16_t)(20 + rnd() % (GFX_H - 30));
    g->phase = (uint8_t)rnd();
}

/* a small sine, -8..8, of an 8-bit angle */
static int wob(int a) {
    a &= 255;
    const int t = a < 128 ? a : 255 - a;   /* 0..127..0 */
    return (t - 64) / 8;
}

/* on the screen: last frame's grains put back, this frame's drawn */
static void grains_step(uint8_t *fb, int gust, int f) {
    for (int i = 0; i < N_DUST; i++) {
        grain_t *g = &dust[i];
        if (g->ox >= 0)
            for (int k = 0; k < g->olen; k++) {
                const int p = g->oy * GFX_W + g->ox + k;
                fb[p] = ui_bg[p];
            }
        g->ox = -1;
        g->x -= g->speed * gust;   /* gust: 256 = calm */
        if (g->x < -(4 << 8)) grain_new(g, false);
        const int y = g->y0 + wob(g->phase + f * (g->speed + 3)) * (12 - g->speed) / 6;
        if (y < 0 || y >= GFX_H) continue;
        const int x0 = g->x >> 8, len = g->speed > 7 ? 2 : 1;   /* the fast ones a little blurred */
        if (x0 < 0 || x0 + len > GFX_W) continue;
        const uint8_t c = (uint8_t)(C_GRAIN + clampi(g->speed * 8 / 12 + (int)(rnd() & 1) - 1, 8));
        bool drawn = false;
        for (int k = 0; k < len; k++) {
            const int p = y * GFX_W + x0 + k;
            if (scene_at(p) >= 0) fb[p] = c, drawn = true;
        }
        if (drawn) g->ox = (int16_t)x0, g->oy = (int16_t)y, g->olen = (uint8_t)len;
    }
}

/* ---- text over the landscape: outlined ---- */

static void outlined_center(const font_t *f, int y, const char *s, uint8_t ramp) {
    const int w = text_width(f, s, -1), x = GFX_W / 2 - w / 2;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            if (dx * dx + dy * dy <= 5 && (dx || dy)) text_draw(f, x + dx, y + dy, s, RAMP_SHADOW);
    text_draw(f, x, y, s, ramp);
}

/* PRESS START: in the background (the storm goes round it), its one colour
 * pulsing through the palette */
#define C_PRESS C_SPARE1

void welcome_run(const char *board, const char *version, const char *clocks) {
    palette();
    landscape(ui_bg);
    gfx_target(ui_bg);
    doomlogo_draw(GFX_W / 2 - doomlogo_width("IDTECH1", &big) / 2, LOGO_Y, "IDTECH1", &big);
    static const uint8_t grey_rows[PIX_H] = {RAMP_CHROME + 15, RAMP_CHROME + 15, RAMP_CHROME + 14,
                                             RAMP_CHROME + 13, RAMP_CHROME + 12, RAMP_CHROME + 11,
                                             RAMP_CHROME + 10};
    pix_draw_center(GFX_W / 2, 30, "FRANK", 4, 0, grey_rows, C_BLACK);
    outlined_center(&font_bold, SUB_Y, "DOOM  \xC2\xB7  HERETIC  \xC2\xB7  HEXEN  \xC2\xB7  STRIFE", RAMP_TEXT);
    outlined_center(&font_small, SUB_Y + 22, "id Tech 1 for the RP2350 boards", RAMP_TEXT);
    /* the version, the board and its clocks, and the author, at the foot (frank-nes's) */
    char foot[96];
    snprintf(foot, sizeof foot, "v%s  \xC2\xB7  %s  \xC2\xB7  %s", version, board, clocks);
    outlined_center(&font_small, FOOT1_Y, foot, RAMP_TEXT);
    outlined_center(&font_small, FOOT2_Y, "\xC2\xA9 2024-2026 Mikhail Matveev, https://rh1.tech", RAMP_TEXT);
    pix_draw_center(GFX_W / 2, PRESS_Y, ui_hal_kbd_hints() ? "PRESS ENTER" : "PRESS START", 3, C_PRESS, NULL, C_BLACK);
    gfx_target(NULL);
    memcpy(ui_back, ui_bg, GFX_W * GFX_H);
    for (int i = 0; i < N_DUST; i++) grain_new(&dust[i], true), dust[i].ox = -1;
    int drift = 0;
    ui_show(0);
    ui_present();
    ui_input_flush();

    uint8_t *fb = ui_hal_fb();
    bool done = false;
    for (int f = 0; f < FRAMES && !done; f++) {
        if (ui_input(NULL)) done = true;
        /* the gusts: the wind's speed and the haze rise and fall together */
        const int t = f % 180, swell = t < 90 ? t : 180 - t;   /* 0..90 */
        const int gust = 220 + swell * 3;                      /* 220..490 */
        drift += 2 + swell / 30;
        /* PRESS START glows and dims */
        const int ph = f % 64, glow = ph < 32 ? ph : 64 - ph;   /* 0..32 */
        pal_set(C_PRESS, pal_mix(0x6A3C06, RGB_GOLD, 64 + glow * 6));
        ui_show(f < 16 ? ui_ease_io(f + 1, 16) : 256);
        ui_hal_wait_vblank();
        clouds_step(fb, f & 3, drift, 60 + swell * 2);
        grains_step(fb, gust, f);
    }
    ui_fade_out(16);
}
