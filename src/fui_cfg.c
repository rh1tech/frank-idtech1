/*
 * Board settings that live outside the games' config files, because they
 * apply before a game is chosen: CPU and PSRAM clocks, the picture shift,
 * the keyboard layout and the WAD started at boot. Plain key=value lines in
 * frank-idtech1.ini at the root of the SD card.
 *
 * The clocks, as frank-nes and frank-genesis have them: the image starts
 * at the safe ones, FRANK_CPU_MHZ (252, composite 504) / 66 / 66 MHz; the
 * settings' (504 / 126 / 126 by default) are put to work here, before the
 * picture and the sound start, and the PSRAM is tested at them. A clock
 * that does not work must not lock the board out: while a start with them
 * is on trial, watchdog scratch 3 says so and the watchdog is short; the
 * menus coming up end the trial. A start that hangs or crashes before then
 * comes back with the mark set, and the settings go to the safe clocks, as
 * after a failed PSRAM test. DEL held at power-on (frank-sdk: DVI) puts the
 * sound back on the board's output and the clocks back to 504 / 126 / 126.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "fui.h"
#include "ff.h"
#include "HDMI.h"
#include "frank/platform.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "hardware/xip_cache.h"
#include "frank/psram.h"
#include "frank/video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INI_PATH "frank-idtech1.ini"

fui_cfg_t fui_cfg;
bool fui_clocks_reverted;

static bool guard_armed;

extern int keyboard_layout;                  // drivers/hid_doomkeys.c

static void load(void) {
    memset(&fui_cfg, 0, sizeof(fui_cfg));
    fui_cfg.crt_strength = 5;
    fui_cfg.welcome = 1;
    fui_cfg_default_clocks();
    FIL f;
    if (f_open(&f, INI_PATH, FA_READ) != FR_OK) return;
    char line[64];
    while (f_gets(line, sizeof(line), &f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
        const int n = atoi(v);
        if (!strcmp(line, "cpu_mhz")) fui_cfg.cpu_mhz = n ? n : FUI_CPU_DEFAULT;   // 0 was "the build's"
        else if (!strcmp(line, "psram_mhz")) fui_cfg.psram_mhz = n ? n : FUI_MEM_DEFAULT;
        else if (!strcmp(line, "flash_mhz")) fui_cfg.flash_mhz = n ? n : FUI_MEM_DEFAULT;
        else if (!strcmp(line, "shift_x")) fui_cfg.shift_x = n;
        else if (!strcmp(line, "shift_y")) fui_cfg.shift_y = n;
        else if (!strcmp(line, "keyboard")) fui_cfg.keyboard = n;
        else if (!strcmp(line, "autostart")) snprintf(fui_cfg.autostart, sizeof(fui_cfg.autostart), "%s", v);
        else if (!strcmp(line, "audio")) {
            fui_cfg.audio = FUI_AUDIO_ANALOG;   // "analog", "auto", "i2s" and anything unknown
            for (int k = 0; k < FUI_AUDIO_COUNT; k++)
                if (!strcmp(v, fui_audio_names[k])) fui_cfg.audio = k;
        }
        else if (!strcmp(line, "tv")) fui_cfg.tv_pal = !strcmp(v, "pal");
        else if (!strcmp(line, "crt")) {
            for (int k = 0; k < FUI_CRT_COUNT; k++)
                if (!strcmp(v, fui_crt_names[k])) fui_cfg.crt = k;
        }
        else if (!strcmp(line, "crt_strength")) fui_cfg.crt_strength = n < 0 ? 0 : n > 10 ? 10 : n;
        else if (!strcmp(line, "welcome")) fui_cfg.welcome = n != 0;
    }
    f_close(&f);
}

static bool write(void) {
    FIL f;
    if (f_open(&f, INI_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
    f_printf(&f, "cpu_mhz=%d\npsram_mhz=%d\nflash_mhz=%d\nshift_x=%d\nshift_y=%d\nkeyboard=%d\nautostart=%s\naudio=%s\ntv=%s\n"
                 "crt=%s\ncrt_strength=%d\nwelcome=%d\n",
             fui_cfg.cpu_mhz, fui_cfg.psram_mhz, fui_cfg.flash_mhz, fui_cfg.shift_x, fui_cfg.shift_y, fui_cfg.keyboard,
             fui_cfg.autostart, fui_audio_names[fui_cfg.audio < FUI_AUDIO_COUNT ? fui_cfg.audio : 0],
             fui_cfg.tv_pal ? "pal" : "ntsc", fui_crt_names[fui_cfg.crt < FUI_CRT_COUNT ? fui_cfg.crt : 0],
             fui_cfg.crt_strength, fui_cfg.welcome);
    return f_close(&f) == FR_OK;
}

bool fui_cfg_save(void) { return write(); }

// The clocks the picture can take: 640x480 wants a multiple of 126 MHz,
// PIO HDMI a multiple of 252 (a 378 there is 504, or 252 on a board whose
// top is lower)
int fui_cfg_fit_cpu(int mhz) {
    if (IDTECH_CPU_FIXED) return FRANK_CPU_MHZ;
    if (mhz != 252 && mhz != 378 && mhz != 504) return FUI_CPU_DEFAULT;
#if (FRANK_VIDEO_HDMI_BACKEND_PIO || FRANK_VIDEO_USE_PIO) && !FRANK_VIDEO_OUT_VGA && !FRANK_VIDEO_OUT_COMPOSITE
    if (mhz == 378) return FRANK_BOARD_CPU_MHZ >= 504 ? 504 : 252;
#endif
    return mhz;
}

// the memories' tops: the board file's (its tuned speeds), 133 / 66 without
int fui_cfg_psram_top(void) {
#ifdef FRANK_BOARD_PSRAM_MHZ
    return FRANK_BOARD_PSRAM_MHZ;
#else
    return 133;
#endif
}
int fui_cfg_flash_top(void) {
#ifdef FRANK_BOARD_FLASH_MHZ
    return FRANK_BOARD_FLASH_MHZ;
#else
    return 66;
#endif
}

void fui_cfg_default_clocks(void) {
    fui_cfg.cpu_mhz = IDTECH_CPU_FIXED ? FRANK_CPU_MHZ : FUI_CPU_DEFAULT;
    fui_cfg.psram_mhz = FUI_MEM_DEFAULT;
    fui_cfg.flash_mhz = FUI_MEM_DEFAULT;
}

static void safe_clocks(void) {
    fui_cfg.cpu_mhz = FRANK_CPU_MHZ;
    fui_cfg.psram_mhz = fui_cfg.flash_mhz = FUI_MEM_SAFE;
}

static bool is_safe(void) {
    return fui_cfg.cpu_mhz == FRANK_CPU_MHZ && fui_cfg.psram_mhz == FUI_MEM_SAFE && fui_cfg.flash_mhz == FUI_MEM_SAFE;
}

// frank-sdk sets voltage, flash timing and the clock in a safe order; the
// board file's flash read delay at its own clock and flash speed, the rule's
// at any other
static void set_clocks(int cpu, int psram, int flash) {
    const unsigned v = cpu >= 500   ? VREG_VOLTAGE_1_65   // 504, the one-pin composite's 501
                       : cpu >= 378 ? VREG_VOLTAGE_1_50
                       : cpu > 252  ? VREG_VOLTAGE_1_30   // the one-pin composite's 315
                                    : VREG_VOLTAGE_1_10;
    int rx = -1;
#if defined(FRANK_BOARD_FLASH_RXDELAY) && defined(FRANK_BOARD_FLASH_MHZ)
    if (cpu == FRANK_BOARD_CPU_MHZ && flash >= FRANK_BOARD_FLASH_MHZ) rx = FRANK_BOARD_FLASH_RXDELAY;
#endif
    xip_cache_clean_all();   // nothing written back to the PSRAM at the new timing but new data
    if (!frank_clocks_apply((unsigned)cpu, v, (unsigned)flash, rx)) printf("clocks: %d MHz cannot be made\n", cpu);
    frank_psram_retime((unsigned)psram);
    frank_console_reclock();
}

// a pattern and its inverse over a block of the PSRAM, past the cache
#define TEST_BYTES (256u * 1024u)
static bool psram_test(void) {
    uint32_t *buf = frank_psram_malloc(TEST_BYTES);
    if (!buf) return true;   // nothing to test with
    volatile uint32_t *u = (volatile uint32_t *)((uintptr_t)buf - FRANK_PSRAM_BASE + FRANK_PSRAM_NOCACHE);
    bool ok = true;
    for (uint32_t inv = 0; inv < 2 && ok; inv++) {
        for (unsigned i = 0; i < TEST_BYTES / 4; i++) u[i] = (i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv;
        for (unsigned i = 0; i < TEST_BYTES / 4 && ok; i++) ok = u[i] == ((i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv);
    }
    xip_cache_invalidate_range((uintptr_t)buf - XIP_BASE, TEST_BYTES);
    free(buf);
    return ok;
}

// watchdog scratch 3 (frank-sdk keeps 0, 5 and 6): a start on trial
#define SCRATCH 3
#define TRYING 0x49440001u   // "ID"

const char *const fui_audio_names[FUI_AUDIO_COUNT] = {"auto", "hdmi", "speaker", "headphones", "hat"};
const char *const fui_crt_names[FUI_CRT_COUNT] = {"off", "scanlines", "grille"};

// "~C audio auto|hdmi|speaker|headphones|hat~": the sound output from the
// next start, saved (the bench)
static void cmd_audio(const char *args) {
    int k = 0;
    while (k < FUI_AUDIO_COUNT && strcmp(args, fui_audio_names[k])) k++;
    if (!strcmp(args, "analog")) k = FUI_AUDIO_ANALOG;
    if (k == FUI_AUDIO_COUNT) {
        printf("audio: %s (audio auto|hdmi|speaker|headphones|hat)\n", fui_audio_names[fui_cfg.audio]);
        return;
    }
    fui_cfg.audio = k;
    printf("audio: %s from the next start, %s\n", fui_audio_names[k], write() ? "saved" : "NOT saved");
}

// the bench, without a keyboard or a board that hangs: "~C dvi~" is DEL at
// power-on (frank-sdk's forced DVI); "~C hang~" restarts as a start that
// hung at the chosen clocks would
static void cmd_dvi(const char *a) {
    (void)a;
    frank_video_force_dvi();
}
static void cmd_hang(const char *a) {
    (void)a;
    printf("hang: restarting with the trial mark set\n");
    watchdog_hw->scratch[SCRATCH] = TRYING;
    frank_reboot_clean(false);
}

bool fui_cfg_boot(void) {
    const uint32_t mark = watchdog_hw->scratch[SCRATCH];
    watchdog_hw->scratch[SCRATCH] = 0;
    load();
    frank_console_add("audio", cmd_audio, "auto|hdmi|speaker|headphones|hat: the sound output from the next start (saved)");
    frank_console_add("dvi", cmd_dvi, "as DEL held at power-on: DVI, the sound and clocks to their defaults (saved)");
    frank_console_add("hang", cmd_hang, "restart as a start that hung at the chosen clocks (the bench)");
    keyboard_layout = fui_cfg.keyboard;
    fui_cfg.cpu_mhz = fui_cfg_fit_cpu(fui_cfg.cpu_mhz);
    if (fui_cfg.psram_mhz > fui_cfg_psram_top()) fui_cfg.psram_mhz = fui_cfg_psram_top();
    if (fui_cfg.flash_mhz > fui_cfg_flash_top()) fui_cfg.flash_mhz = fui_cfg_flash_top();
    if (is_safe()) return false;
    if (mark == TRYING) {
        printf("clocks: the last start at %d / %d / %d MHz did not finish: back to %d / %d / %d\n", fui_cfg.cpu_mhz,
               fui_cfg.psram_mhz, fui_cfg.flash_mhz, FRANK_CPU_MHZ, FUI_MEM_SAFE, FUI_MEM_SAFE);
        safe_clocks();
        fui_clocks_reverted = true;
        write();
        return false;
    }
    watchdog_hw->scratch[SCRATCH] = TRYING;   // a hang from here: the safe clocks next time
    frank_watchdog_start(8000);
    guard_armed = true;
    set_clocks(fui_cfg.cpu_mhz, fui_cfg.psram_mhz, fui_cfg.flash_mhz);
    if (!psram_test()) {
        printf("clocks: the PSRAM failed its test at %d MHz: back to %d / %d / %d\n", fui_cfg.psram_mhz,
               FRANK_CPU_MHZ, FUI_MEM_SAFE, FUI_MEM_SAFE);
        set_clocks(FRANK_CPU_MHZ, FUI_MEM_SAFE, FUI_MEM_SAFE);
        safe_clocks();
        fui_clocks_reverted = true;
        write();
    }
    printf("clocks: %lu / %d / %d MHz (CPU / PSRAM / flash at most)\n", (unsigned long)(clock_get_hz(clk_sys) / 1000000),
           fui_cfg.psram_mhz, fui_cfg.flash_mhz);
    return true;   // the SD card's SPI clock moved: mount it again
}

// DEL held at power-on (frank-sdk forced DVI): the sound on the board's
// output and the clocks 504 / 126 / 126 from the next start, saved, so the
// next boots start in DVI too
void fui_cfg_dvi_check(void) {
    static bool done;
    if (done || !frank_video_dvi_forced()) return;
    done = true;
    fui_cfg.audio = FUI_AUDIO_ANALOG;
    fui_cfg_default_clocks();
    printf("DEL at power-on: DVI, the sound on the board's output, the clocks %d / %d / %d MHz: %s\n", fui_cfg.cpu_mhz,
           fui_cfg.psram_mhz, fui_cfg.flash_mhz, write() ? "saved" : "NOT saved");
}

void fui_cfg_boot_ok(void) {
    frank_boot_ok();  // frank-sdk's boot guard: this boot counts as good
    if (!guard_armed) return;
    guard_armed = false;
    watchdog_hw->scratch[SCRATCH] = 0;   // the clocks work
    frank_watchdog_start(16000);  // the platform's period again
}

void fui_cfg_feed(void) {
    frank_watchdog_feed();
}

void fui_cfg_apply_shift(void) {
    int x = fui_cfg.shift_x, y = fui_cfg.shift_y;
    x = x < -32 ? -32 : x > 32 ? 32 : x;
    y = y < -32 ? -32 : y > 32 ? 32 : y;
    graphics_set_shift(x, y);
}
