/*
 * frank-idtech1 — a word lettered as the DOOM logo is: bevelled letters,
 * taller towards both ends, machinery above a torn line and brick below
 * it, lit yellow rims, a black outline and shadow. From the 320x240
 * welcome screen of frank-idtech1 2.x, any size now.
 *
 * Its colours are the palette's last LOGO_COLORS entries (theme.h's
 * LOGO_BASE): doomlogo_palette() sets them in pal_master.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

/* the logo's size: cw a glyph cell's width, h the letters' height at the
 * middle, gap between letters, flare the extra height at the ends (1/256),
 * ps the size of the face's pattern and the rims (1 at 320x240) */
typedef struct {
    int cw, h, gap, flare, ps;
} doomlogo_size_t;

void doomlogo_palette(void);
/* the width of text at that size */
int doomlogo_width(const char *text, const doomlogo_size_t *sz);
/* The tallest column's top above y (the ends reach higher than y) */
int doomlogo_rise(const doomlogo_size_t *sz);
/* text with the top of its middle at y, into the current target (gfx.h).
 * Letters: I D T E C H 1 O M F R A N K */
void doomlogo_draw(int x, int y, const char *text, const doomlogo_size_t *sz);
