/*
 * frank-idtech1 — the WAD list: the WADs found on the card, the chosen one's
 * title screen (read from the WAD) and facts beside the list.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>

#include "idt_wads.h"

typedef enum { BROWSER_PLAY, BROWSER_SETTINGS } browser_result_t;

/* Shows the list (faded in) with sel chosen, until a WAD is chosen
 * (BROWSER_PLAY, its index in *sel) or the settings are asked for; faded
 * out either way. autostart: the chosen WAD starts by itself after a
 * countdown unless a button is pressed (once). */
browser_result_t browser_run(const idt_wad_t *const *list, int n, int *sel, bool autostart, const char *notice,
                             const char *board, const char *version);
