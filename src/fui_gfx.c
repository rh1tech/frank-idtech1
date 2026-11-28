/*
 * Drawing for the firmware UI: rectangles, bevels and the 6x8 font, into
 * the hidden frame buffer. Everything drawn is marked dirty for
 * fui_present().
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "fui.h"
#include "font6x8.h"
#include <string.h>

void fui_fill(int x, int y, int w, int h, uint8_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > FUI_W) w = FUI_W - x;
    if (y + h > FUI_H) h = FUI_H - y;
    if (w <= 0 || h <= 0) return;
    uint8_t *p = fui_back() + y * FUI_W + x;
    for (int r = 0; r < h; r++, p += FUI_W) memset(p, c, (size_t)w);
    fui_dirty(x, y, w, h);
}

void fui_px(int x, int y, uint8_t c) {
    if ((unsigned)x >= FUI_W || (unsigned)y >= FUI_H) return;
    fui_back()[y * FUI_W + x] = c;
    fui_dirty(x, y, 1, 1);
}

static const uint8_t *glyph(char ch) {
    unsigned u = (unsigned char)ch;
    if (u < 32 || u > 126) u = '?';
    return font6x8[u - 32];
}

/* grad: row r of a glyph in palette index c + r (a colour ramp), else c */
static int text_n(int x, int y, const char *s, int max_chars, uint8_t c, bool grad) {
    uint8_t *fb = fui_back();
    const int x0 = x;
    for (int n = 0; *s && n < max_chars; s++, n++, x += FUI_FONT_W) {
        const uint8_t *g = glyph(*s);
        for (int r = 0; r < FUI_FONT_H; r++) {
            const int yy = y + r;
            if ((unsigned)yy >= FUI_H || !g[r]) continue;
            const uint8_t cr = grad ? (uint8_t)(c + r) : c;
            for (int k = 0; k < FUI_FONT_W; k++) {
                const int xx = x + k;
                if ((g[r] & (0x80 >> k)) && (unsigned)xx < FUI_W) fb[yy * FUI_W + xx] = cr;
            }
        }
    }
    fui_dirty(x0, y, x - x0, FUI_FONT_H);
    return x;
}

int fui_text_n(int x, int y, const char *s, int max_chars, uint8_t c) {
    return text_n(x, y, s, max_chars, c, false);
}

int fui_text_ramp(int x, int y, const char *s, int max_chars, uint8_t ramp) {
    return text_n(x, y, s, max_chars, ramp, true);
}

int fui_text(int x, int y, const char *s, uint8_t c) {
    return fui_text_n(x, y, s, 1 << 30, c);
}

int fui_text_w(const char *s) {
    return (int)strlen(s) * FUI_FONT_W;
}

void fui_text_center(int x0, int x1, int y, const char *s, uint8_t c) {
    fui_text(x0 + (x1 - x0 - fui_text_w(s)) / 2, y, s, c);
}

void fui_text_right(int x1, int y, const char *s, uint8_t c) {
    fui_text(x1 - fui_text_w(s), y, s, c);
}

void fui_bevel(int x, int y, int w, int h, bool raised, uint8_t lt, uint8_t dk) {
    const uint8_t a = raised ? lt : dk, b = raised ? dk : lt;
    fui_fill(x, y, w, 1, a);
    fui_fill(x, y, 1, h, a);
    fui_fill(x, y + h - 1, w, 1, b);
    fui_fill(x + w - 1, y, 1, h, b);
}
