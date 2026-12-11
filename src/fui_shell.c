/*
 * The welcome screen, in the look of DOOM: the title as the DOOM logo is
 * drawn (bevelled, extruded, taller towards its ends), hell rock behind it,
 * the WAD list in the red menu font with the blinking skull at the choice,
 * in a riveted metal panel, and DOOM's fire burning along the bottom (the
 * PlayStation version's spreading fire) with the board's clocks, the
 * copyrights and the repository URL over it. Errors get a red title bar
 * and a hint. Nothing here comes from a WAD: Heretic, Hexen and Strife
 * cards get the same screen.
 *
 * All drawing goes to the hidden buffer and is shown at vblank
 * (fui_present), one frame per vblank: the list, the skull and the fire
 * never flicker. The engine's first frame flips in with its own palette, so
 * the welcome stays up while the WAD loads.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "fui.h"
#include "doomkeys.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "frank/audio.h"
#include "frank/video.h"
#include "frank/input.h"
#include <stdio.h>
#include <string.h>

#ifndef FRANK_VERSION
#define FRANK_VERSION "?"
#endif
#define BOARD_NAME FRANK_BOARD_ID  // frank-sdk's board header: "M2", "NA"...

/* palette */
enum {
    C_BG = 0, C_TEXT, C_HI, C_ERR, C_DIM, C_PANEL, C_METAL_LT, C_METAL, C_METAL_DK, C_ERRBAR,
    C_WHITE, C_BLACK, C_FILE, C_BONE0, C_BONE1, C_BONE2, C_EYE, C_PANEL_LT, C_MORTAR, C_LED,
    C_BRICK = 32,      /* 8 steps: the title's lower face */
    C_TECH = 40,       /* 6 steps: its upper face, the machinery */
    C_RIM = 48,        /* 4 steps: its lit rims, top to bottom */
    C_RIM_DK = 52,     /* 2 steps: its shaded rims */
    C_FIRE = 64,       /* 37 steps: DOOM's fire, black to white */
    C_ROCK = 104,      /* 8 steps */
    C_RED = 112,       /* 8 steps: the menu font, a glyph row each */
    C_GOLD = 120,      /* 8 steps: the chosen WAD */
};

/* layout (320x240) */
#define LOGO_Y 8        /* the title's top at its middle; its ends reach higher */
#define LOGO_H 42       /* its height at the middle */
#define LOGO_FLARE 96   /* the extra height at its ends, in 1/256 */
#define LOGO_CW 7       /* a glyph cell's width */
#define LOGO_GAP 5
#define SUB_Y 66
#define PX0 22
#define PY0 86
#define PX1 298
#define PY1 194
#define BEVEL 4
#define TX0 34
#define TX1 286
#define LIST_Y 94
#define ROW_H 10
#define LIST_ROWS 8
#define HINT_Y 180
#define FIRE_Y 202      /* 8 px of rock under the panel, then fire to the bottom */
#define FIRE_W (FUI_W / 2)
#define FIRE_H ((FUI_H - FIRE_Y) / 2)
#define FIRE_TOP 30     /* the hottest step fed in: yellow, not white, under the text */
#define FOOT_Y 207

static void ramp(uint8_t base, int n, const uint32_t *stops, int nstops) {
    for (int i = 0; i < n; i++) {
        const int pos = i * (nstops - 1) * 256 / (n - 1), k = pos >> 8, f = pos & 255;
        const uint32_t a = stops[k], b = stops[k + 1 < nstops ? k + 1 : k];
        uint32_t rgb = 0;
        for (int sh = 0; sh <= 16; sh += 8) {
            const int ca = (int)(a >> sh & 255), cb = (int)(b >> sh & 255);
            rgb |= (uint32_t)(ca + (cb - ca) * f / 256) << sh;
        }
        fui_pal((uint8_t)(base + i), rgb);
    }
}

static void palette(void) {
    static const uint32_t base[] = {
        [C_BG] = 0x000000,       [C_TEXT] = 0xC8C0B4,     [C_HI] = 0xFFC830,
        [C_ERR] = 0xFF3C28,      [C_DIM] = 0x8C8070,      [C_PANEL] = 0x0E0A08,
        [C_METAL_LT] = 0x9C8C78, [C_METAL] = 0x5E5244,    [C_METAL_DK] = 0x2A221A,
        [C_ERRBAR] = 0x8C0A06,   [C_WHITE] = 0xFFFFFF,    [C_BLACK] = 0x000000,
        [C_FILE] = 0x8C6A50,     [C_BONE0] = 0xE8DCC0,    [C_BONE1] = 0xB0A080,
        [C_BONE2] = 0x786850,    [C_EYE] = 0xFF2010,      [C_PANEL_LT] = 0x1C1410,
        [C_MORTAR] = 0x7A3410,   [C_LED] = 0xFFE060,
    };
    for (unsigned i = 0; i < sizeof(base) / sizeof(base[0]); i++) fui_pal((uint8_t)i, base[i]);

    /* the title: orange brick, blue-grey machinery, yellow rims */
    static const uint32_t brick[] = {0xFFC070, 0xF09040, 0xD86420, 0xB04414};
    ramp(C_BRICK, 8, brick, 4);
    static const uint32_t tech[] = {0x16222C, 0x34505E, 0x648A9A, 0xA0C4CC};
    ramp(C_TECH, 6, tech, 4);
    static const uint32_t rim[] = {0xFFF4C0, 0xFFD070, 0xF8A040, 0xE87830};
    ramp(C_RIM, 4, rim, 4);
    fui_pal(C_RIM_DK, 0xB03C14);
    fui_pal(C_RIM_DK + 1, 0x6A1A08);
    /* DOOM's fire: Fabien Sanglard's table of the PlayStation fire */
    static const uint32_t fire[37] = {
        0x070707, 0x1F0707, 0x2F0F07, 0x470F07, 0x571707, 0x671F07, 0x771F07, 0x8F2707,
        0x9F2F07, 0xAF3F07, 0xBF4707, 0xC74707, 0xDF4F07, 0xDF5707, 0xDF5707, 0xD75F07,
        0xD75F07, 0xD7670F, 0xCF6F0F, 0xCF770F, 0xCF7F0F, 0xCF8717, 0xC78717, 0xC78F17,
        0xC7971F, 0xBF9F1F, 0xBF9F1F, 0xBFA727, 0xBFA727, 0xBFAF2F, 0xB7AF2F, 0xB7B72F,
        0xB7B737, 0xCFCF6F, 0xDFDF9F, 0xEFEFC7, 0xFFFFFF,
    };
    for (int i = 0; i < 37; i++) fui_pal((uint8_t)(C_FIRE + i), fire[i]);
    static const uint32_t rock[] = {0x0C0604, 0x24120C, 0x3E2216, 0x5A3422};
    ramp(C_ROCK, 8, rock, 4);
    static const uint32_t red[] = {0xFFB4A0, 0xF05038, 0xB81810, 0x640000};
    ramp(C_RED, 8, red, 4);
    static const uint32_t gold[] = {0xFFFFB0, 0xFFD840, 0xD08C00, 0x704000};
    ramp(C_GOLD, 8, gold, 4);
}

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
    int v = vnoise(x, y, 5) * 5 + vnoise(x + 77, y, 3) * 2 + (int)(hash2(x, y) & 255);
    v /= 8;                                           /* 0..255 */
    /* ridges: the value noise folded at its middle */
    const int r = vnoise(x + 31, y + 9, 4) - 128;
    if (r > -10 && r < 10) v -= 60;
    if (v < 0) v = 0;
    return (uint8_t)(C_ROCK + (v * 8 >> 8));
}

static void rock_fill(int x0, int y0, int x1, int y1) {
    uint8_t *fb = fui_back();
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) fb[y * FUI_W + x] = rock(x, y);
    fui_dirty(x0, y0, x1 - x0, y1 - y0);
}

/* ---- the title: IDTECH1, lettered as the DOOM logo is ---- */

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
    {'D', 6, {"#####1", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##",
              "4####3", ".4##3."}},
    {'T', 6, {"######", "4####3", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..",
              "..##..", "..43.."}},
    {'E', 5, {"#####", "##...", "##...", "##...", "####.", "##...", "##...", "##...", "#####",
              "4###3"}},
    {'C', 6, {"2####1", "##..##", "##....", "##....", "##....", "##....", "##....", "##..##",
              "4####3", ".4##3."}},
    {'H', 6, {"##..##", "##..##", "##..##", "##..##", "######", "######", "##..##", "##..##",
              "##..##", "43..43"}},
    {'1', 4, {".2##", "2###", "..##", "..##", "..##", "..##", "..##", "..##", "..##", "..43"}},
};

static const char *const logo_text = "IDTECH1";
static int logo_w;          /* its width in px */

static const lglyph_t *lglyph(char ch) {
    for (unsigned i = 0; i < sizeof(lglyphs) / sizeof(lglyphs[0]); i++)
        if (lglyphs[i].ch == ch) return &lglyphs[i];
    return &lglyphs[0];
}

static void logo_measure(void) {
    logo_w = 0;
    for (const char *p = logo_text; *p; p++) logo_w += lglyph(*p)->w * LOGO_CW + (p[1] ? LOGO_GAP : 0);
}

/* column x's height and top: taller towards both ends, a quarter of it up */
static void logo_col(int x, int *top, int *h) {
    const int half = logo_w / 2, d = (x < half ? half - x : x - half) * 256 / half;
    *h = LOGO_H + LOGO_H * LOGO_FLARE * d / (256 * 256);
    *top = LOGO_Y - (*h - LOGO_H) / 4;
}

static bool logo_in(int x, int y) {
    if (x < 0 || x >= logo_w) return false;
    int top, h;
    logo_col(x, &top, &h);
    if (y < top || y >= top + h) return false;
    int lx = x;
    const lglyph_t *g = NULL;
    for (const char *p = logo_text; *p; p++) {
        g = lglyph(*p);
        const int gw = g->w * LOGO_CW;
        if (lx < gw) break;
        lx -= gw + LOGO_GAP;
        if (lx < 0) return false;           /* in a gap */
    }
    const int col = lx / LOGO_CW, u = (lx % LOGO_CW) * 256 / LOGO_CW + 128 / LOGO_CW;
    const int pos = (y - top) * 10 * 256 / h, row = pos >> 8, v = pos & 255;
    switch (g->rows[row][col]) {
    case '#': return true;
    case '1': return v >= u;
    case '2': return v >= 255 - u;
    case '3': return v <= 255 - u;
    case '4': return v <= u;
    default: return false;
    }
}

/* the face: machinery above a torn zigzag line, brick below it */
static uint8_t logo_face(int x, int y, int top, int h) {
    const int period = 46, t = (x + 20) % period;
    const int tri = (t < period / 2 ? t : period - t) * 256 / (period / 2);   /* 0..256 */
    const int split = top + h * (300 + 260 * (256 - tri) / 256) / 1000 + (int)(hash2(x, 7) % 3) - 1;
    if (y < split) {
        /* pipes and boxes: lines on a jittered grid over a shaded noise */
        if (hash2(x / 5, y / 7) % 23 == 0 && ((x + y) & 1)) return C_LED;
        if ((x % 6 == 0 && (hash2(x / 6, y / 9) & 1)) || (y % 5 == 0 && (hash2(x / 8, y / 5) & 1)))
            return C_TECH;
        return (uint8_t)(C_TECH + 1 + vnoise(x * 2, y * 2, 3) * 5 / 256);
    }
    /* brick: courses of 5 px, staggered, the mortar dark */
    const int course = (y - split) / 5, bx = x + (course & 1) * 6;
    if ((y - split) % 5 == 4 || bx % 12 == 0) return C_MORTAR;
    int shade = (y - split) * 6 / (top + h - split + 1) + (int)(hash2(bx / 12, course) % 3) - 1;
    if (shade < 0) shade = 0;
    if (shade > 7) shade = 7;
    return (uint8_t)(C_BRICK + shade);
}

static void logo_draw(int x0) {
    uint8_t *fb = fui_back();
    int ymin, ymax, h;
    logo_col(0, &ymin, &h);
    ymax = ymin + h;
    for (int y = ymin - 2; y < ymax + 4; y++) {
        const int fy = y;
        if ((unsigned)fy >= FUI_H) continue;
        for (int x = -2; x < logo_w + 4; x++) {
            const int fx = x0 + x;
            if ((unsigned)fx >= FUI_W) continue;
            int col = -1;
            if (logo_in(x, y)) {
                int top, hh;
                logo_col(x, &top, &hh);
                const int band = (y - top) * 4 / hh;       /* the rims shade down the letter */
                if (!logo_in(x, y - 1) || !logo_in(x - 1, y) || !logo_in(x - 1, y - 1))
                    col = C_RIM + (band > 1 ? 1 : 0);
                else if (!logo_in(x, y - 2) || !logo_in(x - 2, y) || !logo_in(x - 2, y - 2))
                    col = C_RIM + 1 + (band > 1 ? 1 : 0);
                else if (!logo_in(x, y + 1) || !logo_in(x + 1, y) || !logo_in(x + 1, y + 1))
                    col = C_RIM_DK + 1;
                else if (!logo_in(x, y + 2) || !logo_in(x + 2, y) || !logo_in(x + 2, y + 2))
                    col = C_RIM_DK;
                else
                    col = logo_face(x, y, top, hh);
            } else if (logo_in(x - 2, y - 2) || logo_in(x - 1, y - 1) || logo_in(x + 1, y) ||
                       logo_in(x, y + 1) || logo_in(x - 1, y) || logo_in(x, y - 1)) {
                col = C_BLACK;   /* the outline, and a shadow down and right */
            }
            if (col >= 0) fb[fy * FUI_W + fx] = (uint8_t)col;
        }
    }
    fui_dirty(x0 - 2, ymin - 2, logo_w + 6, ymax - ymin + 6);
}

/* ---- DOOM's fire ---- */

static uint8_t fire[FIRE_W * FIRE_H];
static uint32_t rng = 0x1234567u;

static uint32_t rnd(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static const char *foot_hint;

static void outlined(int x0, int x1, int y, const char *s, uint8_t c) {
    const int x = x0 + (x1 - x0 - fui_text_w(s)) / 2;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx || dy) fui_text(x + dx, y + dy, s, C_BLACK);
    fui_text(x, y, s, c);
}

static void footer(void) {
    char line[64];
    if (foot_hint) {
        outlined(0, FUI_W, FOOT_Y, foot_hint, C_HI);
    } else {
        const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
        const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
        const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
        char snd[8];
        const char *a = frank_audio_name();
        int i = 0;
        for (; a[i] && i < 7; i++) snd[i] = (char)(a[i] >= 'a' && a[i] <= 'z' ? a[i] - 32 : a[i]);
        snd[i] = 0;
#if FRANK_VIDEO_OUT_VGA
        const char *vid = "VGA";
#elif FRANK_VIDEO_OUT_COMPOSITE
        const char *vid = "TV";
#elif FRANK_VIDEO_HDMI_MURM
        const char *vid = "DVI";
#else
        // HDMI only while the sound goes to it (or will, before a game opened it)
        const bool hdmi = !frank_video_dvi_forced() &&
                          (strcmp(a, "none") ? !strcmp(a, "hdmi") : fui_cfg.audio == FUI_AUDIO_HDMI);
        const char *vid = hdmi ? "HDMI" : "DVI";
#endif
        snprintf(line, sizeof(line), "%s %s CPU %u PSRAM %u FLASH %u%s%s", BOARD_NAME, vid, sys,
                 m1 ? sys / m1 : 0, m0 ? sys / m0 : 0, strcmp(snd, "NONE") ? " " : "",
                 strcmp(snd, "NONE") ? snd : "");
        outlined(0, FUI_W, FOOT_Y, line, C_TEXT);
    }
    outlined(0, FUI_W, FOOT_Y + 11, "Port (c) 2026 Mikhail Matveev", C_TEXT);
    outlined(0, FUI_W, FOOT_Y + 22, "github.com/rh1tech/frank-idtech1", C_WHITE);
}

static void fire_init(void) {
    memset(fire, 0, sizeof(fire));
    memset(fire + (FIRE_H - 1) * FIRE_W, FIRE_TOP, FIRE_W);
}

/* one step of the spread (each cell takes the one below it, a little
 * cooler, drifted sideways), then the strip drawn 2x2 over the rock, and
 * the footer over that */
static void fire_step(void) {
    for (int x = 0; x < FIRE_W; x++)
        for (int y = 1; y < FIRE_H; y++) {
            const int src = y * FIRE_W + x, v = fire[src];
            if (!v) {
                fire[src - FIRE_W] = 0;
                continue;
            }
            const uint32_t r = rnd() & 3;
            int dst = src - FIRE_W - (int)r + 1;
            if (dst < (y - 1) * FIRE_W) dst += FIRE_W;        /* stay in the row */
            if (dst >= y * FIRE_W) dst -= FIRE_W;
            /* 0..3 cooler a row: DOOM's 0..1 burns out over 200 rows, this strip is 22 */
            const int nv = v - (int)(rnd() & 3);
            fire[dst] = (uint8_t)(nv < 0 ? 0 : nv);
        }
    uint8_t *fb = fui_back();
    for (int y = 0; y < FIRE_H * 2; y++) {
        const int fy = FIRE_Y + y;
        uint8_t *row = fb + fy * FUI_W;
        const uint8_t *cells = fire + (y / 2) * FIRE_W;
        for (int x = 0; x < FUI_W; x++) {
            const int v = cells[x / 2];
            row[x] = v ? (uint8_t)(C_FIRE + v) : rock(x, fy);
        }
    }
    fui_dirty(0, FIRE_Y, FUI_W, FIRE_H * 2);
    footer();
}

/* ---- the panel ---- */

static void rivet(int x, int y) {
    fui_fill(x, y, 3, 3, C_METAL_DK);
    fui_px(x, y, C_METAL_LT);
    fui_px(x + 1, y, C_METAL_LT);
    fui_px(x, y + 1, C_METAL_LT);
}

static void panel(void) {
    /* a frame of worn metal, scratched by the same noise as the rock */
    uint8_t *fb = fui_back();
    for (int y = PY0; y < PY1; y++)
        for (int x = PX0; x < PX1; x++) {
            if (x >= PX0 + BEVEL && x < PX1 - BEVEL && y >= PY0 + BEVEL && y < PY1 - BEVEL) continue;
            const int n = vnoise(x * 4, y, 3);
            fb[y * FUI_W + x] = n < 70 ? C_METAL_DK : n > 190 ? C_METAL_LT : C_METAL;
        }
    fui_dirty(PX0, PY0, PX1 - PX0, PY1 - PY0);
    fui_bevel(PX0, PY0, PX1 - PX0, PY1 - PY0, true, C_METAL_LT, C_BLACK);
    fui_bevel(PX0 + BEVEL - 1, PY0 + BEVEL - 1, PX1 - PX0 - 2 * BEVEL + 2, PY1 - PY0 - 2 * BEVEL + 2,
              false, C_METAL_LT, C_METAL_DK);
    fui_fill(PX0 + BEVEL, PY0 + BEVEL, PX1 - PX0 - 2 * BEVEL, PY1 - PY0 - 2 * BEVEL, C_PANEL);
    rivet(PX0 + 1, PY0 + 1);
    rivet(PX1 - 4, PY0 + 1);
    rivet(PX0 + 1, PY1 - 4);
    rivet(PX1 - 4, PY1 - 4);
}

static void separator(int y) {
    fui_fill(TX0, y, TX1 - TX0, 1, C_METAL_DK);
    fui_fill(TX0, y + 1, TX1 - TX0, 1, C_PANEL_LT);
}

static void screen(const char *hint) {
    fui_dirty_all();
    palette();
    rock_fill(0, 0, FUI_W, FIRE_Y);
    logo_measure();
    logo_draw((FUI_W - logo_w) / 2);
    outlined(0, FUI_W, SUB_Y, "for RP2350  -  frank-idtech1 " FRANK_VERSION, C_TEXT);
    outlined(0, FUI_W, SUB_Y + 10, "Doom, Heretic, Hexen, Strife (c) 1993-96", C_DIM);
    panel();
    separator(HINT_Y - 5);
    foot_hint = hint;
    fire_init();
    fire_step();
}

/* ---- the WAD list ---- */

/* the skull at the chosen WAD, 10x9, its eyes lit or dark (DOOM's skull
 * blinks between two frames) */
static void skull(int x, int y, bool lit) {
    static const char *const art[9] = {
        "..aaaaaa..",
        ".aaaaaaab.",
        "aaaaaaaabb",
        "aEEaaaEEbb",
        "aEEabaEEbc",
        "bbbaNNbbcc",
        ".bbbbbbcc.",
        "..cNcNcN..",
        "..cccccc..",
    };
    for (int r = 0; r < 9; r++)
        for (int k = 0; k < 10; k++) {
            const char ch = art[r][k];
            uint8_t c;
            switch (ch) {
            case 'a': c = C_BONE0; break;
            case 'b': c = C_BONE1; break;
            case 'c': c = C_BONE2; break;
            case 'E': c = lit ? C_EYE : C_BLACK; break;
            case 'N': c = C_BLACK; break;
            default: c = C_PANEL; break;
            }
            fui_px(x + k, y + r, c);
        }
}

#define SKULL_X (TX0 - 1)
#define NAME_X (TX0 + 14)

static void draw_row(const fui_wad_t *w, int row, bool selected, int arrow, bool lit) {
    const int y = LIST_Y + row * ROW_H;
    fui_fill(TX0 - 2, y, TX1 - TX0 + 4, ROW_H, C_PANEL);
    if (w) {
        if (selected) skull(SKULL_X, y, lit);
        fui_text_ramp(NAME_X, y + 1, w->label, 28, selected ? C_GOLD : C_RED);
        fui_text_right(TX1 - 10, y + 1, w->file, selected ? C_TEXT : C_FILE);
    }
    if (arrow) fui_text(TX1 - 6, y + 1, arrow < 0 ? "^" : "v", C_HI);
}

static int row_arrow(int r, int top, int n) {
    if (r == 0 && top > 0) return -1;
    if (r == LIST_ROWS - 1 && top + LIST_ROWS < n) return 1;
    return 0;
}

static void draw_list(const fui_wad_t *list, int n, int sel, int top, bool lit) {
    for (int r = 0; r < LIST_ROWS; r++) {
        const int i = top + r;
        draw_row(i < n ? &list[i] : NULL, r, i == sel, row_arrow(r, top, n), lit);
    }
}

static void hint(const char *s, uint8_t c) {
    fui_fill(TX0, HINT_Y, TX1 - TX0, FUI_FONT_H, C_PANEL);
    fui_text_center(TX0, TX1, HINT_Y, s, c);
}

/* DEL held at power-on, or pressed on the launcher or an error screen: back
 * to plain DVI, the start-up default, for a monitor that shows nothing since
 * the sound was set to HDMI. DVI and no HDMI sound for this boot, and the
 * sound back to Auto (the board's DAC) in frank-idtech1.ini, so the next
 * boots start in DVI too. HID usages: Delete and keypad Delete. k: a key
 * from fui_key, or -1. True when it switched now. */
static bool del_dvi(int k) {
    if (frank_video_dvi_forced()) return false;
    if (k != KEY_DEL && !frank_input_key_held(0x4C) && !frank_input_key_held(0x63)) return false;
    frank_video_force_dvi();
    if (fui_cfg.audio == FUI_AUDIO_HDMI) {
        fui_cfg.audio = FUI_AUDIO_ANALOG;
        fui_cfg_save();
    }
    printf("frank-idtech1: DEL: DVI, sound to Auto\n");
    return true;
}

int fui_shell_select(const fui_wad_t *list, int n, int autostart, const char *notice) {
    screen(NULL);
    int sel = autostart >= 0 ? autostart : 0, top = 0;
    if (sel >= LIST_ROWS) top = sel - LIST_ROWS + 1;
    bool lit = true;
    draw_list(list, n, sel, top, lit);
    if (notice) {
        hint(notice, C_ERR);
    } else {
        hint("Up/Down: select    Enter: start", C_DIM);
    }
    fui_key_flush();

    /* "start at boot": that WAD, unless a key comes within 3 s */
    int countdown = autostart >= 0 ? 3 * 60 + 1 : 0;
    int frames = 0;

    for (;;) {
        if (frames & 1) fire_step();   /* 30 steps a second, as DOOM's 35 */
        if (frames % 14 == 13) {       /* the skull blinks, about DOOM's 8 tics */
            lit = !lit;
            skull(SKULL_X, LIST_Y + (sel - top) * ROW_H, lit);
        }
        fui_present(); /* one frame per vblank */
        if (++frames == 90) fui_cfg_boot_ok(); /* 1.5 s up: the clocks work */
        if (del_dvi(-1)) hint("DEL: DVI, sound back to Auto", C_HI);

        bool go = false;
        if (countdown > 0) {
            if (--countdown % 60 == 0) {
                char msg[48];
                snprintf(msg, sizeof(msg), "Starting %s in %d (any key: list)", list[sel].file,
                         countdown / 60 + 1);
                if (countdown) hint(msg, C_HI);
                else go = true;
            }
        }

        int k;
        while (!go && (k = fui_key(0)) >= 0) {
            const int old_sel = sel, old_top = top;
            if (k == KEY_DEL) {   /* not a key that stops the countdown */
                if (del_dvi(k)) hint("DEL: DVI, sound back to Auto", C_HI);
                continue;
            }
            if (countdown > 0) {  /* any key stops the countdown */
                countdown = 0;
                hint("Up/Down: select    Enter: start", C_DIM);
                continue;
            }
            if (k == KEY_UPARROW || k == 'w') sel = (sel + n - 1) % n;
            else if (k == KEY_DOWNARROW || k == 's') sel = (sel + 1) % n;
            else if (k == KEY_PGUP || k == KEY_HOME) sel = 0;
            else if (k == KEY_PGDN || k == KEY_END) sel = n - 1;
            else if (k == KEY_ENTER || k == KEY_USE) go = true;
            if (go) break;
            if (sel < top) top = sel;
            if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;
            if (top != old_top) {
                draw_list(list, n, sel, top, lit);
            } else if (sel != old_sel) {
                draw_row(&list[old_sel], old_sel - top, false, row_arrow(old_sel - top, top, n), lit);
                draw_row(&list[sel], sel - top, true, row_arrow(sel - top, top, n), lit);
            }
        }
        if (go) {
            char msg[48];
            snprintf(msg, sizeof(msg), "Loading %s...", list[sel].file);
            hint(msg, C_HI);
            fui_present();
            fui_cfg_boot_ok();
            return sel;
        }
    }
}

void fui_shell_error(const char *title, const char *line1, const char *line2, const char *hint_text) {
    screen(hint_text);
    fui_fill(TX0, LIST_Y, TX1 - TX0, 12, C_ERRBAR);
    fui_fill(TX0, LIST_Y, TX1 - TX0, 1, C_ERR);
    fui_text_center(TX0, TX1, LIST_Y + 3, title, C_WHITE);
    if (line1) fui_text_center(TX0, TX1, LIST_Y + 24, line1, C_TEXT);
    if (line2) fui_text_center(TX0, TX1, LIST_Y + 35, line2, C_TEXT);
    for (int frames = 0;; frames++) {
        if (frames & 1) fire_step();
        fui_present();
        if (frames == 90) fui_cfg_boot_ok();
        /* keys dropped, the console served (~BOOT~, ~RST~), the watchdog fed:
         * waiting here for a restart is not a hang */
        int k;
        while ((k = fui_key(0)) >= 0) del_dvi(k);
        del_dvi(-1);
        fui_cfg_feed();
    }
}
