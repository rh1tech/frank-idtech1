/*
 * frank-idtech1 — the welcome screen: IDTECH1 lettered as the DOOM logo is,
 * over a Martian landscape in a sandstorm, PRESS START blinking; the
 * version, the board, its clocks and the author at the foot.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

/* Until a button or about seven seconds; faded out */
/* clocks: "504 / 126 / 126 MHz" (CPU, PSRAM, flash) */
void welcome_run(const char *board, const char *version, const char *clocks);
