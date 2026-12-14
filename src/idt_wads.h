/*
 * frank-idtech1 — the WADs the firmware knows: which engine runs each, what
 * the launcher says about it, and its title screen read from the WAD itself
 * (TITLEPIC, or Heretic's and Hexen's TITLE) in the colours of its PLAYPAL.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "ui/art.h"

enum { ENGINE_DOOM, ENGINE_HERETIC, ENGINE_HEXEN, ENGINE_STRIFE };

typedef struct {
    const char *file;    /* "doom2.wad" */
    const char *label;   /* "DOOM II" */
    int engine;          /* ENGINE_* */
    const char *year, *studio, *desc;
} idt_wad_t;

/* the known WADs on the card (in / or /idtech1), in the table's order;
 * their count */
int idt_wads_scan(const idt_wad_t **out, int max);
/* the file's size, as the last scan found it */
uint32_t idt_wad_size(const idt_wad_t *w);
/* the file's path on the card ("idtech1/doom2.wad" or "doom2.wad") */
const char *idt_wad_path(const idt_wad_t *w);
const char *idt_engine_name(int engine);
/* the table's entry for a file name, NULL: not one it knows */
const idt_wad_t *idt_wad_find(const char *file);   /* "DOOM", "HERETIC" ... */

/* The WAD's title screen, 320x200 in at most maxc colours; false: none */
bool idt_wad_title(const idt_wad_t *w, art_t *art, int maxc);

/* A picture of 256-colour indices to at most maxc colours (median cut over
 * the colours used, weighted by how much): map[i] is index i's new one,
 * out[0..*n-1] the new colours (0xRRGGBB) */
void idt_reduce(const uint8_t *px, int npx, const uint8_t (*pal)[3], int maxc, uint8_t map[256],
                uint32_t *out, int *n);
