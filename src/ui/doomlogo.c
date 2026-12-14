/*
 * frank-idtech1 — the DOOM-lettered logo (see doomlogo.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "doomlogo.h"

#include <stdbool.h>
#include <stdint.h>

#include "gfx.h"
#include "palette.h"
#include "theme.h"

/* the colours: LOGO_BASE + */
enum { L_BRICK = 0, L_TECH = 8, L_RIM = 14, L_RIM_DK = 18, L_LED = 20, L_MORTAR = 21 };

static void ramp_n(int base, int n, const uint32_t *stops, int nstops) {
    for (int i = 0; i < n; i++) {
        const int pos = i * (nstops - 1) * 256 / (n - 1), k = pos >> 8, f = pos & 255;
        const uint32_t a = stops[k], b = stops[k + 1 < nstops ? k + 1 : k];
        uint32_t rgb = 0;
        for (int sh = 0; sh <= 16; sh += 8) {
            const int ca = (int)(a >> sh & 255), cb = (int)(b >> sh & 255);
            rgb |= (uint32_t)(ca + (cb - ca) * f / 256) << sh;
        }
        pal_set(base + i, rgb);
    }
}

void doomlogo_palette(void) {
    /* orange brick, blue-grey machinery, yellow rims */
    static const uint32_t brick[] = {0xFFC070, 0xF09040, 0xD86420, 0xB04414};
    ramp_n(LOGO_BASE + L_BRICK, 8, brick, 4);
    static const uint32_t tech[] = {0x16222C, 0x34505E, 0x648A9A, 0xA0C4CC};
    ramp_n(LOGO_BASE + L_TECH, 6, tech, 4);
    static const uint32_t rim[] = {0xFFF4C0, 0xFFD070, 0xF8A040, 0xE87830};
    ramp_n(LOGO_BASE + L_RIM, 4, rim, 4);
    pal_set(LOGO_BASE + L_RIM_DK, 0xB03C14);
    pal_set(LOGO_BASE + L_RIM_DK + 1, 0x6A1A08);
    pal_set(LOGO_BASE + L_LED, 0xFFE060);
    pal_set(LOGO_BASE + L_MORTAR, 0x7A3410);
}

/* ---- the letters ---- */

/* Each glyph on a grid of cells, 10 rows: '#' full, '.' empty, and half
 * cells cut on a diagonal, named by the corner they keep: '1' bottom left,
 * '2' bottom right, '3' top left, '4' top right. The corners chamfered, the
 * bottoms pointed. */
typedef struct {
    char ch;
    uint8_t w;
    const char *rows[10];
} lglyph_t;

static const lglyph_t lglyphs[] = {
    {'I', 3, {"###", "###", "###", "###", "###", "###", "###", "###", "###", "4#3"}},
    {'D', 6, {"#####1", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "4####3", ".4##3."}},
    {'T', 6, {"######", "4####3", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "..43.."}},
    {'E', 5, {"#####", "##...", "##...", "##...", "####.", "##...", "##...", "##...", "#####", "4###3"}},
    {'C', 6, {"2####1", "##..##", "##....", "##....", "##....", "##....", "##....", "##..##", "4####3", ".4##3."}},
    {'H', 6, {"##..##", "##..##", "##..##", "##..##", "######", "######", "##..##", "##..##", "##..##", "43..43"}},
    {'1', 4, {".2##", "2###", "..##", "..##", "..##", "..##", "..##", "..##", "..##", "..43"}},
    {'O', 6, {"2####1", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "4####3", ".4##3."}},
    {'M', 8, {"##1..2##", "###22###", "########", "##.##.##", "##....##", "##....##", "##....##", "##....##",
              "##....##", "43....43"}},
    {'F', 5, {"#####", "##...", "##...", "##...", "####.", "##...", "##...", "##...", "##...", "43..."}},
    {'R', 6, {"#####1", "##..##", "##..##", "##..##", "#####3", "##.##.", "##..##", "##..##", "##..##", "43..43"}},
    {'A', 6, {"2####1", "##..##", "##..##", "##..##", "######", "##..##", "##..##", "##..##", "##..##", "43..43"}},
    {'N', 6, {"##1.##", "###1##", "######", "##4###", "##.4##", "##..##", "##..##", "##..##", "##..##", "43..43"}},
    {'K', 6, {"##..2#", "##.2#3", "##2#3.", "####..", "###...", "####..", "##4#1.", "##.4#1", "##..##", "43..43"}},
    {' ', 3, {"...", "...", "...", "...", "...", "...", "...", "...", "...", "..."}},
};

static const lglyph_t *lglyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    for (unsigned i = 0; i < sizeof lglyphs / sizeof lglyphs[0]; i++)
        if (lglyphs[i].ch == ch) return &lglyphs[i];
    return &lglyphs[0];
}

int doomlogo_width(const char *text, const doomlogo_size_t *sz) {
    int w = 0;
    for (const char *p = text; *p; p++) w += lglyph(*p)->w * sz->cw + (p[1] ? sz->gap : 0);
    return w;
}

/* the state of one drawing */
static const char *t_text;
static const doomlogo_size_t *t_sz;
static int t_w, t_y;

/* column x's height and top: taller towards both ends, a quarter of it up */
static void logo_col(int x, int *top, int *h) {
    const int half = t_w / 2, d = (x < half ? half - x : x - half) * 256 / (half ? half : 1);
    *h = t_sz->h + t_sz->h * t_sz->flare * d / (256 * 256);
    *top = t_y - (*h - t_sz->h) / 4;
}

int doomlogo_rise(const doomlogo_size_t *sz) { return sz->h * sz->flare / 256 / 4 + 2 * sz->ps; }

static bool logo_in(int x, int y) {
    if (x < 0 || x >= t_w) return false;
    int top, h;
    logo_col(x, &top, &h);
    if (y < top || y >= top + h) return false;
    int lx = x;
    const lglyph_t *g = NULL;
    for (const char *p = t_text; *p; p++) {
        g = lglyph(*p);
        const int gw = g->w * t_sz->cw;
        if (lx < gw) break;
        lx -= gw + t_sz->gap;
        if (lx < 0) return false;   /* in a gap */
    }
    if (!g) return false;
    const int cw = t_sz->cw;
    const int col = lx / cw, u = (lx % cw) * 256 / cw + 128 / cw;
    const int pos = (y - top) * 10 * 256 / h, row = pos >> 8, v = pos & 255;
    if (col >= g->w || row >= 10) return false;
    switch (g->rows[row][col]) {
    case '#': return true;
    case '1': return v >= u;
    case '2': return v >= 255 - u;
    case '3': return v <= 255 - u;
    case '4': return v <= u;
    default: return false;
    }
}

/* ---- the face ---- */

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

/* machinery above a torn zigzag line, brick below it (in pattern units:
 * pixels / ps) */
static uint8_t logo_face(int x, int y, int top, int h) {
    const int ps = t_sz->ps;
    const int px = x / ps, py = y / ps, ptop = top / ps, ph = h / ps;
    const int period = 46, t = (px + 20) % period;
    const int tri = (t < period / 2 ? t : period - t) * 256 / (period / 2);   /* 0..256 */
    const int split = ptop + ph * (300 + 260 * (256 - tri) / 256) / 1000 + (int)(hash2(px, 7) % 3) - 1;
    if (py < split) {
        /* pipes and boxes: lines on a jittered grid over a shaded noise */
        if (hash2(px / 5, py / 7) % 23 == 0 && ((px + py) & 1)) return LOGO_BASE + L_LED;
        if ((px % 6 == 0 && (hash2(px / 6, py / 9) & 1)) || (py % 5 == 0 && (hash2(px / 8, py / 5) & 1)))
            return LOGO_BASE + L_TECH;
        return (uint8_t)(LOGO_BASE + L_TECH + 1 + vnoise(px * 2, py * 2, 3) * 5 / 256);
    }
    /* brick: courses of 5, staggered, the mortar dark */
    const int course = (py - split) / 5, bx = px + (course & 1) * 6;
    if ((py - split) % 5 == 4 || bx % 12 == 0) return LOGO_BASE + L_MORTAR;
    int shade = (py - split) * 6 / (ptop + ph - split + 1) + (int)(hash2(bx / 12, course) % 3) - 1;
    if (shade < 0) shade = 0;
    if (shade > 7) shade = 7;
    return (uint8_t)(LOGO_BASE + L_BRICK + shade);
}

void doomlogo_draw(int x0, int y0, const char *text, const doomlogo_size_t *sz) {
    t_text = text;
    t_sz = sz;
    t_w = doomlogo_width(text, sz);
    t_y = 0;
    uint8_t *fb = gfx_target_buf();
    const int r = sz->ps;   /* a rim's width */
    int ymin, h;
    logo_col(0, &ymin, &h);
    const int ymax = ymin + h;
    for (int y = ymin - 2 * r; y < ymax + 4 * r; y++) {
        const int fy = y0 + y;
        if ((unsigned)fy >= GFX_H) continue;
        for (int x = -2 * r; x < t_w + 4 * r; x++) {
            const int fx = x0 + x;
            if ((unsigned)fx >= GFX_W) continue;
            int col = -1;
            if (logo_in(x, y)) {
                int top, hh;
                logo_col(x, &top, &hh);
                const int band = (y - top) * 4 / hh;   /* the rims shade down the letter */
                if (!logo_in(x, y - r) || !logo_in(x - r, y) || !logo_in(x - r, y - r))
                    col = LOGO_BASE + L_RIM + (band > 1 ? 1 : 0);
                else if (!logo_in(x, y - 2 * r) || !logo_in(x - 2 * r, y) || !logo_in(x - 2 * r, y - 2 * r))
                    col = LOGO_BASE + L_RIM + 1 + (band > 1 ? 1 : 0);
                else if (!logo_in(x, y + r) || !logo_in(x + r, y) || !logo_in(x + r, y + r))
                    col = LOGO_BASE + L_RIM_DK + 1;
                else if (!logo_in(x, y + 2 * r) || !logo_in(x + 2 * r, y) || !logo_in(x + 2 * r, y + 2 * r))
                    col = LOGO_BASE + L_RIM_DK;
                else
                    col = logo_face(x, y, top, hh);
            } else if (logo_in(x - 2 * r, y - 2 * r) || logo_in(x - r, y - r) || logo_in(x + r, y) ||
                       logo_in(x, y + r) || logo_in(x - r, y) || logo_in(x, y - r)) {
                col = C_BLACK;   /* the outline, and a shadow down and right */
            }
            if (col >= 0) fb[fy * GFX_W + fx] = (uint8_t)col;
        }
    }
}
