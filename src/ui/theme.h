/*
 * frank-idtech1 — the menus' colours and palette layout: DOOM's: a page of
 * charred rock, gunmetal greys, DOOM's yellow-orange for what is chosen.
 *
 *   0..15    flat colours
 *   16..127  seven 16-step ramps for anti-aliased text and shapes, each from
 *            the colour it is drawn on to its own
 *   128..143 the header and footer ramp (bar -> white): never faded
 *   144..231 a picture (a WAD's title screen, the paused game): 88 colours
 *   232..255 the DOOM-lettered logo (doomlogo.h): on every page
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdint.h>

#define C_BG        0
#define C_BAR       1
#define C_CARD      2
#define C_DIVIDER   3
#define C_ACCENT    4
#define C_ACCENT_DARK 5
#define C_WHITE     6
#define C_BLACK     7
#define C_GREY      8   /* gunmetal, light */
#define C_GREY_MID  9
#define C_GREY_DARK 10  /* gunmetal, dark */
#define C_SEL       11  /* a chosen row */
#define C_GOLD      12
#define C_SEL_DIM   13  /* a chosen row when its list is not the one in use */
#define C_GOLD_DARK 14  /* the folder icon's outline */
#define C_SPARE1    15

#define RAMP_TEXT   16  /* page -> text */
#define RAMP_MUTED  32  /* page -> secondary text */
#define RAMP_ACCENT 48  /* page -> yellow-orange */
#define RAMP_SHADOW 64  /* page -> black */
#define RAMP_CARD   80  /* page -> card */
#define RAMP_ONCARD 96  /* card -> text */
#define RAMP_ONSEL  112 /* chosen row -> its dark text */
#define RAMP_CHROME 128 /* bar -> white */

#define ART_BASE    144
#define ART_COLORS  88
#define LOGO_BASE   232
#define LOGO_COLORS 24

#define RGB_PAGE      0x140E0CU   /* charred: a warm near-black */
#define RGB_BAR       0x0A0706U
#define RGB_CARD      0x261C18U
#define RGB_DIVIDER   0x3C2C24U
#define RGB_TEXT      0xF2E8DCU
#define RGB_MUTED     0xA8988AU
#define RGB_ACCENT    0xF0A020U   /* DOOM's yellow-orange: the logo's rims, the fire's flames */
#define RGB_ACCENT_DARK 0x6A4006U
#define RGB_ONSEL     0x1A0E04U   /* text on the accent: dark, as on DOOM's yellow */
#define RGB_GREY      0x9C8C78U   /* gunmetal */
#define RGB_GREY_MID  0x5E5244U
#define RGB_GREY_DARK 0x2A221AU
#define RGB_SEL       RGB_ACCENT    /* the accent ramp draws the chosen row */
#define RGB_SEL_DIM   0x3A2A10U
#define RGB_GOLD      0xFFC830U
#define RGB_GOLD_DARK 0xB07800U
#define RGB_SHADOW    0x000000U

/* The menus' palette into pal_master (the art entries left alone) */
void theme_load_palette(void);
