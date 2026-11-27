/*
 * frank-idtech1 - id Tech 1 games for RP2350
 * Supports: Doom, Heretic, Hexen, Strife
 * Main entry point. The clocks, the flash's Quad Enable, PSRAM and the heap
 * are frank-sdk's (its constructor, before main): the build's FRANK_CPU_MHZ.
 */
#include "doomgeneric.h"
#include "frank/platform.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include <stdio.h>

// Game selection from doomgeneric.c dispatcher
extern int active_game;

int main() {
    frank_init("frank-idtech1", FRANK_VERSION);

    printf("System Clock: %lu MHz\n", clock_get_hz(clk_sys) / 1000000);
    printf("Starting game engine...\n");

    // Game name will be determined by WAD selection in DG_StartScreen
    const char *game_name = "idtech1";
    char *argv[] = {(char *)game_name, NULL};
    doomgeneric_Create(1, argv);

    while (1) {
        doomgeneric_Tick();
    }

    return 0;
}
