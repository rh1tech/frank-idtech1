/*
 * frank-idtech1 firmware UI: the welcome screen (WAD selector) and the F12
 * settings window, drawn off screen and shown at vertical blank.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef FUI_H_INCLUDED
#define FUI_H_INCLUDED

#include <stdbool.h>
#include <stdint.h>

#define FUI_W 320
#define FUI_H 240

/* ---- fui_video.c: two PSRAM frame buffers, flipped at vblank ---- */

void fui_video_init(void);           // allocate both buffers, show the first
uint8_t *fui_back(void);             // the hidden buffer (also DG_ScreenBuffer)
uint8_t *fui_front(void);            // the buffer on screen
void fui_dirty(int x, int y, int w, int h);
void fui_dirty_all(void);
void fui_pal(uint8_t i, uint32_t rgb);  // staged; loaded with the next present
void fui_present(void);              // show the back buffer (and staged palette) at
                                     // vblank, then bring the new back up to date
void fui_sync_back(void);            // back := front, after any pending flip
void fui_game_frame(bool palette);   // engine frame in the back buffer: flip, no copy
void fui_wait_back(void);            // the back buffer is free to draw into

/* ---- fui_gfx.c: drawing into the back buffer (marks it dirty) ---- */

#define FUI_FONT_W 6
#define FUI_FONT_H 8

void fui_fill(int x, int y, int w, int h, uint8_t c);
void fui_px(int x, int y, uint8_t c);
int fui_text(int x, int y, const char *s, uint8_t c);            // returns end x
int fui_text_n(int x, int y, const char *s, int max_chars, uint8_t c);
int fui_text_w(const char *s);
void fui_text_center(int x0, int x1, int y, const char *s, uint8_t c);
void fui_text_right(int x1, int y, const char *s, uint8_t c);
// a glyph row r in palette index ramp + r (an 8-step colour ramp)
int fui_text_ramp(int x, int y, const char *s, int max_chars, uint8_t ramp);
// 1 px bevel: raised = lit edge top/left
void fui_bevel(int x, int y, int w, int h, bool raised, uint8_t lt, uint8_t dk);

/* ---- fui_cfg.c: frank-idtech1.ini, the board's own settings ---- */

typedef struct {
    int cpu_mhz;          // 252, 378, 504 (the safe one: the image's, FRANK_CPU_MHZ)
    int psram_mhz;        // the PSRAM's top speed: 66 (safe) .. the board's
    int flash_mhz;        // the flash's top speed: 66 (safe) .. the board's
    int shift_x, shift_y; // picture shift, pixels
    int keyboard;         // layout: 0 US, 1 UK, 2 DE, 3 FR
    char autostart[16];   // a WAD to start at boot, "" for the selector
    int audio;            // the sound output, from the next start: FUI_AUDIO_*
    int tv_pal;           // composite: PAL (1) or NTSC (0), from the next start
    int crt;              // the CRT look: FUI_CRT_* (frank-sdk's FRANK_CRT_*)
    int crt_strength;     // how dark its scanlines, 0..10
    int welcome;          // the welcome screen at boot
} fui_cfg_t;

enum { FUI_CRT_OFF, FUI_CRT_SCANLINES, FUI_CRT_GRILLE, FUI_CRT_COUNT };
extern const char *const fui_crt_names[FUI_CRT_COUNT];   // as the ini spells them

// the sound output (frank-sdk): auto (a HAT, the DAC or PWM, as it finds
// them), HDMI (the TV), the board's codec to its speaker or its headphone
// jack only (TLV320: FRANK Z0, Next), a PCM5122 DAC HAT. One the board lacks
// falls back to auto.
enum { FUI_AUDIO_ANALOG = 0, FUI_AUDIO_HDMI = 1, FUI_AUDIO_SPEAKER = 2, FUI_AUDIO_HEADPHONES = 3,
       FUI_AUDIO_HAT = 4, FUI_AUDIO_COUNT };
extern const char *const fui_audio_names[FUI_AUDIO_COUNT];  // as the ini spells them

extern fui_cfg_t fui_cfg;
extern bool fui_clocks_reverted;  // the last boot with custom clocks failed

#define FUI_CPU_DEFAULT 504
#define FUI_MEM_DEFAULT 126
#define FUI_MEM_SAFE 66
bool fui_cfg_boot(void);
void fui_cfg_default_clocks(void);   // 504 / 126 / 126
int fui_cfg_fit_cpu(int mhz);         // a clock this picture takes
int fui_cfg_psram_top(void), fui_cfg_flash_top(void);
void fui_cfg_dvi_check(void);         // DEL at power-on: the defaults back, saved       // read; apply the clocks (true: remount the SD card)
void fui_cfg_boot_ok(void);    // the welcome screen is up: clocks proven
void fui_cfg_feed(void);       // keep the boot watchdog quiet meanwhile
bool fui_cfg_save(void);
void fui_cfg_apply_shift(void);

/* ---- per-game settings glue (src/<game>/fs_glue.c) ---- */

typedef struct {
    const char *game;
    int *sfx_volume, *music_volume;      // 0..15
    int *mouse_sensitivity;              // 0..9 in the menus
    int *screenblocks;                   // 3..11
    int *messages;                       // NULL: not offered
    int *voice_volume;                   // Strife, 0..15, or NULL
    int *snd_channels;                   // 1..16, from the next start
    int *detail;                         // Doom: 0 high, 1 low, or NULL
    int *show_talk;                      // Strife: dialogue text, or NULL
    void (*apply_sfx)(void);
    void (*apply_music)(void);
    void (*apply_screen)(void);
    void (*apply_voice)(void);
    int *menu_active;                    // the game's own menu is open
    int *use_analog;                     // gamepad: analog sticks
    int *joy_move, *joy_turn, *joy_look; // gamepad sensitivities, look NULL in Doom
} fs_glue_t;

const fs_glue_t *fs_glue_active(void);  // game_dispatch.c, by active_game

#endif
