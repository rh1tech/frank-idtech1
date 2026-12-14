/*
 * frank-idtech1 — the game block: the SRAM the four engines' code, data and
 * .bss take (one stretch, CMakeLists.txt's linker script), lent to the
 * menus' 640x480 screen while they are shown.
 *
 * Before a game (the welcome screen, the WAD list) the block is the menus'
 * alone; idt_mem_game_fresh() loads the engines' data again from the flash
 * and zeroes their .bss once the WAD is chosen. Over a running game,
 * idt_mem_game_out() puts the part the menus take aside in PSRAM and
 * idt_mem_game_in() brings it back: nothing in the engines may run between
 * the two (their code in RAM is in the block too).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* the menus' 640x480 screen, at the block's start */
uint8_t *idt_mem_screen(void);
/* the rest of the block after the screen (the PIO video's 640x480 tables) */
uint8_t *idt_mem_spare(size_t *n);

/* the engines' data as the flash has it, their .bss zero */
void idt_mem_game_fresh(void);
/* a running game's part of the block to PSRAM and back; false: no PSRAM */
bool idt_mem_game_out(void);
void idt_mem_game_in(void);
bool idt_mem_game_is_out(void);
