/*
 * frank-idtech1 — the game block (see idt_mem.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "idt_mem.h"

#include <stdio.h>
#include <string.h>

#include "psram_allocator.h"

/* the linker script's (CMakeLists.txt) */
/* the overlay (.bss) from start to bss_end, the engines' .data from there to end */
extern uint8_t __idt_game_start__[], __idt_game_bss_end__[], __idt_game_data__[], __idt_game_end__[];
extern const uint8_t __idt_game_load__[];

#define SCREEN_BYTES (640 * 480)
#define BLOCK_BYTES ((size_t)(__idt_game_end__ - __idt_game_start__))

static bool is_out;
static size_t out_bytes;

uint8_t *idt_mem_screen(void) { return __idt_game_start__; }

uint8_t *idt_mem_spare(size_t *n) {
    if (n) *n = BLOCK_BYTES - SCREEN_BYTES;
    return __idt_game_start__ + SCREEN_BYTES;
}

void idt_mem_game_fresh(void) {
    memset(__idt_game_start__, 0, (size_t)(__idt_game_bss_end__ - __idt_game_start__));
    memcpy(__idt_game_data__, __idt_game_load__, (size_t)(__idt_game_end__ - __idt_game_data__));
    is_out = false;
    printf("game block: %u KB at %p, fresh\n", (unsigned)(BLOCK_BYTES / 1024), __idt_game_start__);
}

/* all of it: the menus take the screen and, on PIO, the 640x480 tables after it */
bool idt_mem_game_out(void) {
    if (is_out) return true;
    uint8_t *aside = psram_get_reserve(BLOCK_BYTES);
    if (!aside) return false;
    memcpy(aside, __idt_game_start__, BLOCK_BYTES);
    out_bytes = BLOCK_BYTES;
    is_out = true;
    return true;
}

void idt_mem_game_in(void) {
    if (!is_out) return;
    memcpy(__idt_game_start__, psram_get_reserve(out_bytes), out_bytes);
    is_out = false;
}

bool idt_mem_game_is_out(void) { return is_out; }
