/*
 * Board settings that live outside the games' config files, because they
 * apply before a game is chosen: CPU and PSRAM clocks, the picture shift,
 * the keyboard layout and the WAD started at boot. Plain key=value lines in
 * frank-idtech1.ini at the root of the SD card.
 *
 * A clock that does not work must not lock the board out: before booting
 * with clocks other than the build's, the file is marked "clock_try=1" and
 * the watchdog is set short; the welcome screen clears both once it has been
 * up for a while. A boot that crashes or hangs before then comes back with
 * the mark still set, and the clocks go back to the build's (frank-sdk's
 * boot guard counts that boot as one failure of the three it allows).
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INI_PATH "frank-idtech1.ini"

fui_cfg_t fui_cfg;
bool fui_clocks_reverted;

static bool clock_try;
static bool guard_armed;

extern int keyboard_layout;                  // drivers/hid_doomkeys.c

static void load(void) {
    memset(&fui_cfg, 0, sizeof(fui_cfg));
    fui_cfg.crt_strength = 5;
    fui_cfg.welcome = 1;
    clock_try = false;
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
        if (!strcmp(line, "cpu_mhz")) fui_cfg.cpu_mhz = n;
        else if (!strcmp(line, "psram_mhz")) fui_cfg.psram_mhz = n;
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
        else if (!strcmp(line, "clock_try")) clock_try = n != 0;
    }
    f_close(&f);
}

static bool write(bool try_mark) {
    FIL f;
    if (f_open(&f, INI_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
    f_printf(&f, "cpu_mhz=%d\npsram_mhz=%d\nshift_x=%d\nshift_y=%d\nkeyboard=%d\nautostart=%s\naudio=%s\ntv=%s\n"
                 "crt=%s\ncrt_strength=%d\nwelcome=%d\nclock_try=%d\n",
             fui_cfg.cpu_mhz, fui_cfg.psram_mhz, fui_cfg.shift_x, fui_cfg.shift_y, fui_cfg.keyboard,
             fui_cfg.autostart, fui_audio_names[fui_cfg.audio < FUI_AUDIO_COUNT ? fui_cfg.audio : 0],
             fui_cfg.tv_pal ? "pal" : "ntsc", fui_crt_names[fui_cfg.crt < FUI_CRT_COUNT ? fui_cfg.crt : 0],
             fui_cfg.crt_strength, fui_cfg.welcome, try_mark ? 1 : 0);
    return f_close(&f) == FR_OK;
}

bool fui_cfg_save(void) {
    return write(guard_armed);  // a boot on trial keeps its mark (DEL on the launcher)
}

// frank-sdk sets voltage, flash timing and the clock in a safe order; the
// board file's flash values are for its own clock, 66 MHz at any other
static void set_cpu(int mhz) {
    const unsigned v = mhz >= 504 ? VREG_VOLTAGE_1_65 : mhz >= 378 ? VREG_VOLTAGE_1_50 : VREG_VOLTAGE_1_10;
#ifdef FRANK_FLASH_RXDELAY
    const int rx = mhz == FRANK_BOARD_CPU_MHZ ? FRANK_FLASH_RXDELAY : -1;
#else
    const int rx = -1;
#endif
    frank_clocks_apply((unsigned)mhz, v, mhz == FRANK_BOARD_CPU_MHZ ? FRANK_FLASH_MHZ : 66, rx);
    frank_console_reclock();
}

// The clocks this build's picture can take: 640x480 needs a multiple of 126
// MHz, PIO HDMI and DVI (murm) a multiple of 252
static int fit_cpu(int mhz) {
    if (mhz != 252 && mhz != 378 && mhz != 504) return 0;
#if (FRANK_VIDEO_HDMI_BACKEND_PIO || FRANK_VIDEO_USE_PIO || FRANK_VIDEO_HDMI_MURM) && !FRANK_VIDEO_OUT_VGA && \
    !FRANK_VIDEO_OUT_COMPOSITE
    if (mhz == 378) return FRANK_BOARD_CPU_MHZ >= 504 ? 504 : 252;  // FZ: 378 is its top
#endif
    return mhz;
}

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
    printf("audio: %s from the next start, %s\n", fui_audio_names[k], write(false) ? "saved" : "NOT saved");
}

bool fui_cfg_boot(void) {
    load();
    frank_console_add("audio", cmd_audio, "auto|hdmi|speaker|headphones|hat: the sound output from the next start (saved)");
    keyboard_layout = fui_cfg.keyboard;
    fui_cfg.cpu_mhz = fui_cfg.cpu_mhz ? fit_cpu(fui_cfg.cpu_mhz) : 0;

    const bool custom = (fui_cfg.cpu_mhz && fui_cfg.cpu_mhz != FRANK_CPU_MHZ)
                     || (fui_cfg.psram_mhz && fui_cfg.psram_mhz != FRANK_PSRAM_MHZ);
    if (custom && clock_try) {
        /* the last boot with these clocks did not reach the welcome screen */
        fui_cfg.cpu_mhz = fui_cfg.psram_mhz = 0;
        fui_clocks_reverted = true;
        write(false);
        return false;
    }
    if (!custom) {
        if (clock_try) write(false);
        return false;
    }

    write(true);
    frank_watchdog_start(8000);
    guard_armed = true;
    bool moved = false;
    if (fui_cfg.cpu_mhz && fui_cfg.cpu_mhz != (int)(clock_get_hz(clk_sys) / 1000000)) {
        set_cpu(fui_cfg.cpu_mhz);
        moved = true;  // the SD card's SPI clock moved: mount it again
    }
    // the PSRAM's divider follows clk_sys; its top speed is the setting's,
    // or the board file's at its own clock, 133 MHz at any other
    if (moved || fui_cfg.psram_mhz) {
        const int sys = (int)(clock_get_hz(clk_sys) / 1000000);
        frank_psram_retime(fui_cfg.psram_mhz ? (unsigned)fui_cfg.psram_mhz
                           : sys == FRANK_BOARD_CPU_MHZ ? FRANK_PSRAM_MHZ : 133);
    }
    return moved;
}

void fui_cfg_boot_ok(void) {
    frank_boot_ok();  // frank-sdk's boot guard: this boot counts as good
    if (!guard_armed) return;
    guard_armed = false;
    frank_watchdog_start(16000);  // the platform's period again
    write(false);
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
