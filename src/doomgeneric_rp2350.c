#include "doomgeneric.h"
#include "doomtype.h"
#include "pico/stdlib.h"
#include "pico/stdio.h"
#include "hardware/clocks.h"
#include "HDMI.h"
#include "psram_allocator.h"
#include "hid_doomkeys.h"
#include "frank/platform.h"
#include "frank/input.h"
#include "frank/storage.h"
#include "frank/video.h"
#include "doomkeys.h"
#include "d_event.h"
#include "m_argv.h"
#include "i_system.h"
#include "fui.h"
#include "idt_ui.h"
#include "idt_wads.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* Every software reboot goes through frank-sdk's: core 1 (the video
 * interrupt, PSRAM reads) forced off and the PSRAM out of QPI mode first, or
 * the boot ROM cannot read the flash after the warm reset. Asked for, so not
 * counted as a hang. */
void __attribute__((noreturn)) platform_reboot(bool bootsel) {
    frank_reboot_clean(bootsel);
}

// External variables from i_video.c (when CMAP256 is defined)
extern boolean palette_changed;

// Match struct color from i_video.h (Little Endian: b, g, r, a)
extern struct {
    uint8_t b;
    uint8_t g;
    uint8_t r;
    uint8_t a;
} colors[256];

// External stdio init for FatFS
extern void stdio_fatfs_init(void);

// The engine is running (past the WAD selector): F12 opens the settings
static bool in_game;
static bool settings_requested;

// The WAD being played (for "start at boot")
const char *dg_current_wad = "";

void DG_Init() {
    // The SD card first: frank-idtech1.ini may change the CPU and PSRAM
    // clocks, which has to happen before the picture and the sound start.
    // (frank-sdk set up the build's clocks and the PSRAM before main.)
    FRESULT fr = frank_sd_mount();
    if (fr == FR_OK && fui_cfg_boot()) {
        f_unmount("");
        fr = frank_sd_mount();
    }

    // The screens, the zone, the sounds: all in PSRAM, nothing without it
    if (!frank_psram_size()) {
        printf("frank-idtech1: no PSRAM answered: the games need 8 MB\n");
        for (;;) {
            frank_watchdog_feed();
            frank_console_poll(NULL, NULL);
            sleep_ms(10);
        }
    }

    // Two screen buffers in PSRAM, flipped at vblank (src/fui_video.c);
    // DG_ScreenBuffer is always the hidden one
    fui_video_init();

    // The picture: HDMI, VGA or composite, as built (FRANK_VIDEO_OUT)
    graphics_set_tv_pal(fui_cfg.tv_pal);
    graphics_init(g_out_HDMI);
    // HDMI only when the sound will go to it, as frank_audio sets it once a
    // game opens the sound: the launcher is plain DVI too, or a DVI monitor
    // that refuses the data islands shows nothing before the game
    frank_video_set_dvi(fui_cfg.audio != FUI_AUDIO_HDMI);
#if FRANK_VIDEO_OUT_VGA || FRANK_VIDEO_OUT_COMPOSITE || FRANK_VIDEO_OUT_CVBS
    printf("video: %s (sound setting: %s)\n", frank_video_backend(), fui_audio_names[fui_cfg.audio]);
#else
    printf("video: %s (sound setting: %s)\n", fui_cfg.audio != FUI_AUDIO_HDMI || frank_video_dvi_forced() ? "DVI" : "HDMI",
           fui_audio_names[fui_cfg.audio]);
#endif
    graphics_set_res(320, 240);
    graphics_set_buffer(fui_front());
    fui_cfg_apply_shift();
    graphics_set_crt(fui_cfg.crt, fui_cfg.crt_strength);
    idt_ui_init();
    psram_add_command();

    if (fr != FR_OK) {
        idt_ui_error("NO SD CARD", "The SD card did not mount.", "Put in a FAT32 card with the WADs.",
                     "Restart once the card is in");
    }

    // Set current directory to root (required for relative paths)
    f_chdir("/");

    // Initialize stdio wrapper for FatFS
    stdio_fatfs_init();

    // Keyboards, mice and pads: USB (native or PIO-USB), PS/2, NES/SNES, as
    // the board has them
    frank_input_init();
}

void DG_StartScreen(void) {
    // the welcome screen and the WAD list (src/idt_ui.c), in 640x480
    const idt_wad_t *w = idt_ui_launcher(fui_clocks_reverted ? "Clocks reset: the last start failed" : NULL);
    extern int active_game;
    active_game = w->engine;
    static const char *const engine_arg[] = {"doom", "heretic", "hexen", "strife"};
    static char *new_argv[4];
    static char path[48];
    snprintf(path, sizeof path, "%s", idt_wad_path(w));
    new_argv[0] = (char *)engine_arg[w->engine];
    new_argv[1] = (char *)"-iwad";
    new_argv[2] = (char *)w->file;
    new_argv[3] = NULL;
    myargc = 3;
    myargv = new_argv;
    dg_current_wad = w->file;
    in_game = true;
}

//--------------------------------------------------------------------
// Frames
//--------------------------------------------------------------------

int show_fps = 0;  // "show_fps" in the config: frame rate in the top right

static uint8_t fps_ink, fps_shadow;  // the palette's brightest and darkest
static bool fps_inks_stale = true;

static void find_fps_inks(void) {
    int hi = -1, lo = 1 << 30;
    for (int i = 0; i < 240; i++) {
        const int l = colors[i].r * 3 + colors[i].g * 6 + colors[i].b;
        if (l > hi) { hi = l; fps_ink = (uint8_t)i; }
        if (l < lo) { lo = l; fps_shadow = (uint8_t)i; }
    }
    fps_inks_stale = false;
}

// I_FinishUpdate, after the frame is in DG_ScreenBuffer
void DG_Overlay(void) {
    static uint32_t t0, frames;
    static char text[12];
    frames++;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (now - t0 >= 1000) {
        snprintf(text, sizeof(text), "%lu FPS", (unsigned long)(frames * 1000 / (now - t0)));
        t0 = now;
        frames = 0;
    }
    if (!show_fps || !text[0]) return;
    if (fps_inks_stale) find_fps_inks();
    const int x = FUI_W - 3 - fui_text_w(text);
    fui_text(x + 1, 3, text, fps_shadow);
    fui_text(x, 2, text, fps_ink);
}

// The engine's frame is in DG_ScreenBuffer: show it at the next vblank,
// with the palette if it changed (both in the same blank)
void DG_DrawFrame() {
    const bool pal = palette_changed;
    if (pal) {
        for (int i = 0; i < 256; i++) {
            uint32_t color = (colors[i].r << 16) | (colors[i].g << 8) | colors[i].b;
            graphics_stage_palette((uint8_t)i, color);
        }
        palette_changed = false;
        fps_inks_stale = true;
    }
    fui_game_frame(pal);
    frank_crumb_tick();  // a frame: frank-sdk's stall watcher counts these
}

// I_FinishUpdate: wait for the last flip before drawing into the hidden buffer
void DG_WaitBackBuffer(void) {
    fui_wait_back();
}

// Game time stops while the settings window is open
static uint32_t paused_ms;

void DG_SleepMs(uint32_t ms) {
    sleep_ms(ms);
}

uint32_t DG_GetTicksMs() {
    frank_watchdog_feed();  // the engine asks all the time, loading levels too
    return to_ms_since_boot(get_absolute_time()) - paused_ms;
}

//--------------------------------------------------------------------
// Mouse
//--------------------------------------------------------------------

// Shared by the PS/2 and USB mice: clamp, scale, accelerate, invert, post
// ev_mouse. Y > 0: the mouse moved away from the user (forward).
#define MOUSE_MAX_DELTA 40

int mouse_invert_y = 0;  // "mouse_invert_y" in the config (m_config.c)
int mouse_invert_x = 0;  // "mouse_invert_x"
int mouse_novert = 0;    // "novert": the mouse only turns
int mouse_scale = 2;     // "mouse_scale": counts to game units, 1..8
extern float mouse_acceleration;  // src/common/i_video.c, as Chocolate Doom's
extern int mouse_threshold;

static int clamp_delta(int v) {
    return v > MOUSE_MAX_DELTA ? MOUSE_MAX_DELTA : v < -MOUSE_MAX_DELTA ? -MOUSE_MAX_DELTA : v;
}

// Chocolate Doom's AccelerateMouse: past the threshold, faster
static int accelerate(int v) {
    if (v < 0) return -accelerate(-v);
    if (mouse_threshold > 0 && v > mouse_threshold)
        return (int)((v - mouse_threshold) * mouse_acceleration + mouse_threshold);
    return v;
}

void DG_PostMouse(int buttons, int dx, int dy, int wheel) {
    (void)wheel;
    event_t ev;
    ev.type = ev_mouse;
    ev.data1 = buttons & 0x07;
    ev.data2 = accelerate(clamp_delta(mouse_invert_x ? -dx : dx) * mouse_scale);
    ev.data3 = mouse_novert ? 0 : accelerate(clamp_delta(mouse_invert_y ? -dy : dy) * mouse_scale);
    ev.data4 = 0;
    D_PostEvent(&ev);
}

// The USB host task, PS/2 and the NES port (frank-sdk), at most once a millisecond
static void input_poll(void) {
    static uint32_t last_us;
    const uint32_t now = time_us_32();
    if (now - last_us < 1000) return;
    last_us = now;
    frank_input_poll();
    fui_cfg_dvi_check();  // DEL at power-on (the first 6 s): DVI, its defaults saved
}

static uint8_t mouse_prev_buttons;

// USB and PS/2 mice together (frank-sdk adds them up); dy > 0: away from the user
static void mouse_tick(void) {
    int dx, dy, wheel;
    uint8_t buttons;
    if (!frank_input_mouse(&dx, &dy, &wheel, &buttons)) return;
    if (dx || dy || buttons != mouse_prev_buttons) {
        DG_PostMouse(buttons, dx, dy, wheel);
        mouse_prev_buttons = buttons;
    }
}

//--------------------------------------------------------------------
// Keys made up here: the gamepad's, and releases after the settings
//--------------------------------------------------------------------

#define SYNTH_KEYS 32
static struct { uint8_t pressed, key; } synth[SYNTH_KEYS];
static unsigned synth_wr, synth_rd;

static void synth_key(int pressed, int key) {
    if (synth_wr - synth_rd < SYNTH_KEYS) {
        synth[synth_wr % SYNTH_KEYS].pressed = (uint8_t)pressed;
        synth[synth_wr % SYNTH_KEYS].key = (uint8_t)key;
        synth_wr++;
    }
}

static int synth_pop(int *pressed, unsigned char *key) {
    if (synth_rd == synth_wr) return 0;
    *pressed = synth[synth_rd % SYNTH_KEYS].pressed;
    *key = synth[synth_rd % SYNTH_KEYS].key;
    synth_rd++;
    return 1;
}

//--------------------------------------------------------------------
// Gamepad
//--------------------------------------------------------------------

// The buttons as the games number them (joyb_* in the config)
enum { JB_A, JB_B, JB_X, JB_Y, JB_LB, JB_RB, JB_LT, JB_RT, JB_L3, JB_R3 };

// One pad state from frank-sdk's: the buttons by an Xbox pad's names, the
// sticks -127..127 (+y down)
enum {
    GP_UP = FRANK_PAD_UP, GP_DOWN = FRANK_PAD_DOWN, GP_LEFT = FRANK_PAD_LEFT, GP_RIGHT = FRANK_PAD_RIGHT,
    GP_A = FRANK_PAD_SOUTH, GP_B = FRANK_PAD_EAST, GP_X = FRANK_PAD_WEST, GP_Y = FRANK_PAD_NORTH,
    GP_LB = FRANK_PAD_L1, GP_RB = FRANK_PAD_R1, GP_LT = FRANK_PAD_L2, GP_RT = FRANK_PAD_R2,
    GP_L3 = FRANK_PAD_L3, GP_R3 = FRANK_PAD_R3, GP_BACK = FRANK_PAD_SELECT, GP_START = FRANK_PAD_START,
    GP_HOME = FRANK_PAD_HOME,
};
typedef struct { uint32_t buttons; int8_t lx, ly, rx, ry; } pad_state_t;

int gamepad_dead_zone = 20;   // "gamepad_dead_zone", percent of full deflection
int gamepad_invert_look = 0;  // "gamepad_invert_look"
int gamepad_swap_sticks = 0;  // "gamepad_swap_sticks": left stick turns, right strafes

// pad buttons -> the keys they stand for, by context
typedef struct { uint32_t bit; uint8_t key; } pad_key_t;

static const pad_key_t pad_game_keys[] = {
    {GP_UP, KEY_UPARROW}, {GP_DOWN, KEY_DOWNARROW}, {GP_LEFT, KEY_LEFTARROW},
    {GP_RIGHT, KEY_RIGHTARROW}, {GP_START, KEY_ESCAPE}, {GP_BACK, KEY_F12}, {GP_HOME, KEY_F12},
};
static const pad_key_t pad_menu_keys[] = {  // the game's menu is open
    {GP_UP, KEY_UPARROW}, {GP_DOWN, KEY_DOWNARROW}, {GP_LEFT, KEY_LEFTARROW},
    {GP_RIGHT, KEY_RIGHTARROW}, {GP_START, KEY_ESCAPE}, {GP_BACK, KEY_F12},
    {GP_A, KEY_ENTER}, {GP_RT, KEY_ENTER}, {GP_B, KEY_BACKSPACE}, {GP_Y, 'y'}, {GP_X, 'n'},
    {GP_HOME, KEY_F12},
};

static const pad_key_t *pad_held_map;
static int pad_held_n;
static uint32_t pad_held;  // buttons standing for keys that are down

// Press and release the keys the pad's buttons stand for in this context
static void pad_keys(uint32_t buttons, const pad_key_t *map, int n) {
    if (map != pad_held_map) {  // context changed: let go of the old keys
        for (int i = 0; i < pad_held_n; i++)
            if (pad_held & pad_held_map[i].bit) synth_key(0, pad_held_map[i].key);
        pad_held = 0;
        pad_held_map = map;
        pad_held_n = n;
    }
    uint32_t now = 0;
    for (int i = 0; i < n; i++) {
        const bool down = (buttons & map[i].bit) != 0;
        const bool was = (pad_held & map[i].bit) != 0;
        if (down != was) synth_key(down, map[i].key);
        if (down) now |= map[i].bit;
    }
    pad_held = now;
}

// stick value with the dead zone taken out, as FRACUNIT (65536) at full
static int pad_axis(int v) {
    const int dz = gamepad_dead_zone * 127 / 100;
    if (v > -dz - 1 && v < dz + 1) return 0;
    const int span = 127 - dz;
    const int a = v > 0 ? v - dz : v + dz;
    return span > 0 ? a * 65536 / span : 0;
}

// The pads together: USB (sticks and buttons) and the NES/SNES port. On
// the port, NES A / SNES B fires, NES B / SNES Y uses, SNES A runs, SNES X
// is the automap, L and R change weapons (the USB pad's RT, A, LT, Y, LB,
// RB), Select opens the settings.
static bool get_pad(pad_state_t *p) {
    bool any = false;
    memset(p, 0, sizeof(*p));
    // the console's presses (~C k NAME~, the bench) as a pad's
    p->buttons = idt_inject_pad();
    if (p->buttons) any = true;
    if (frank_input_pad_connected()) {
        int8_t ax[4];
        p->buttons |= frank_input_pad_usb();   // every USB pad at once
        frank_input_pad_axes(0, ax);
        p->lx = ax[0];
        p->ly = ax[1];
        p->rx = ax[2];
        p->ry = ax[3];
        any = true;
    }
#ifdef FRANK_HAS_NESPAD
    // frank-sdk's NES bits: NES A / SNES B is EAST, NES B / SNES Y SOUTH,
    // SNES A WEST, SNES X NORTH
    const uint32_t n = frank_input_pad_nes(0) | frank_input_pad_nes(1);   // either port
    static const struct { uint32_t nes; uint32_t gp; } map[] = {
        {FRANK_PAD_UP, GP_UP}, {FRANK_PAD_DOWN, GP_DOWN}, {FRANK_PAD_LEFT, GP_LEFT},
        {FRANK_PAD_RIGHT, GP_RIGHT}, {FRANK_PAD_START, GP_START}, {FRANK_PAD_SELECT, GP_BACK},
        {FRANK_PAD_EAST, GP_RT}, {FRANK_PAD_SOUTH, GP_A}, {FRANK_PAD_WEST, GP_LT},
        {FRANK_PAD_NORTH, GP_Y}, {FRANK_PAD_L1, GP_LB}, {FRANK_PAD_R1, GP_RB},
    };
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (n & map[i].nes) p->buttons |= map[i].gp;
    any = true;  // unplugged, the port reads no buttons
#endif
    return any;
}

static pad_state_t pad_last;
static bool pad_joy_sent;

static void pad_post_joystick(int buttons, int turn, int forward, int strafe, int look) {
    event_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = ev_joystick;
    ev.data1 = buttons;
    ev.data2 = turn;
    ev.data3 = forward;
    ev.data4 = strafe;
    ev.data5 = look;
    D_PostEvent(&ev);
}

// in the game: the sticks and buttons as the engine's joystick; the D-pad,
// Start and Back as keys
static void pad_game_tick(void) {
    pad_state_t p;
    if (!get_pad(&p)) {
        if (pad_joy_sent) pad_post_joystick(0, 0, 0, 0, 0);
        pad_joy_sent = false;
        pad_keys(0, pad_held_map ? pad_held_map : pad_game_keys, pad_held_map ? pad_held_n : 0);
        return;
    }
    const fs_glue_t *g = fs_glue_active();
    const bool menu = g && g->menu_active && *g->menu_active;

    if (menu) {
        pad_keys(p.buttons, pad_menu_keys, (int)(sizeof(pad_menu_keys) / sizeof(pad_menu_keys[0])));
        if (pad_joy_sent) pad_post_joystick(0, 0, 0, 0, 0);
        pad_joy_sent = false;
        pad_last = p;
        return;
    }
    pad_keys(p.buttons, pad_game_keys, (int)(sizeof(pad_game_keys) / sizeof(pad_game_keys[0])));

    if (pad_joy_sent && !memcmp(&p, &pad_last, sizeof(p))) return;
    pad_last = p;
    static const struct { uint32_t bit; uint8_t jb; } jbuttons[] = {
        {GP_A, JB_A}, {GP_B, JB_B}, {GP_X, JB_X}, {GP_Y, JB_Y}, {GP_LB, JB_LB}, {GP_RB, JB_RB},
        {GP_LT, JB_LT}, {GP_RT, JB_RT}, {GP_L3, JB_L3}, {GP_R3, JB_R3},
    };
    int jb = 0;
    for (unsigned i = 0; i < sizeof(jbuttons) / sizeof(jbuttons[0]); i++)
        if (p.buttons & jbuttons[i].bit) jb |= 1 << jbuttons[i].jb;
    const int lx = pad_axis(p.lx), ly = pad_axis(p.ly), rx = pad_axis(p.rx), ry = pad_axis(p.ry);
    const int look = gamepad_invert_look ? -ry : ry;
    if (gamepad_swap_sticks) pad_post_joystick(jb, lx, ly, rx, look);
    else pad_post_joystick(jb, rx, ly, lx, look);
    pad_joy_sent = true;
}

//--------------------------------------------------------------------
// Keyboard
//--------------------------------------------------------------------

// Keys the engine has seen pressed, released for it when the settings close
static uint32_t keys_down[8];

// The console (frank-sdk's: USB CDC or the UART, the board's): a character
// is a key (pressed and released), Enter, Backspace, Tab, Esc, ANSI arrows /
// Home / End / PgUp / PgDn / Ins / Del / F1..F12. "~BOOT~" (BOOTSEL), "~RST~"
// and "~C cmd~" never get here: getchar_timeout_us() is frank-sdk's wrap,
// which acts on them.
static void console_tap(int key) {
    synth_key(1, key);
    synth_key(0, key);
}

static void console_poll(void) {
    static int esc;          // 0 none, 1 ESC seen, 2 in "ESC ["
    static int num;
    static uint32_t esc_at;
    int ch;
    while ((ch = getchar_timeout_us(0)) >= 0) {
        if (esc == 1) {
            if (ch == '[' || ch == 'O') { esc = 2; num = 0; continue; }
            console_tap(KEY_ESCAPE);
            esc = 0;
        }
        if (esc == 2) {
            if (ch >= '0' && ch <= '9') { num = num * 10 + (ch - '0'); continue; }
            esc = 0;
            static const struct { int n; int key; } tilde[] = {
                {1, KEY_HOME}, {2, KEY_INS}, {3, KEY_DEL}, {4, KEY_END}, {5, KEY_PGUP}, {6, KEY_PGDN},
                {11, KEY_F1}, {12, KEY_F2}, {13, KEY_F3}, {14, KEY_F4}, {15, KEY_F5}, {17, KEY_F6},
                {18, KEY_F7}, {19, KEY_F8}, {20, KEY_F9}, {21, KEY_F10}, {23, KEY_F11}, {24, KEY_F12},
            };
            switch (ch) {
            case 'A': console_tap(KEY_UPARROW); break;
            case 'B': console_tap(KEY_DOWNARROW); break;
            case 'C': console_tap(KEY_RIGHTARROW); break;
            case 'D': console_tap(KEY_LEFTARROW); break;
            case 'H': console_tap(KEY_HOME); break;
            case 'F': console_tap(KEY_END); break;
            case 'P': console_tap(KEY_F1); break;
            case '~':
                for (unsigned i = 0; i < sizeof(tilde) / sizeof(tilde[0]); i++)
                    if (tilde[i].n == num) console_tap(tilde[i].key);
                break;
            }
            continue;
        }
        if (ch == 0x1b) { esc = 1; esc_at = time_us_32(); continue; }
        if (ch == '\r' || ch == '\n') console_tap(KEY_ENTER);
        else if (ch == 0x7f || ch == 8) console_tap(KEY_BACKSPACE);
        else if (ch == '\t') console_tap(KEY_TAB);
        else if (ch >= 'A' && ch <= 'Z') console_tap(ch - 'A' + 'a');
        else if (ch >= 32 && ch < 127) console_tap(ch);
    }
    if (esc == 1 && time_us_32() - esc_at > 30000) {  // a lone ESC
        console_tap(KEY_ESCAPE);
        esc = 0;
    }
}

// Bench hook: a debugger writes 0x100 | key (press) or 0x200 | key
// (release) here over SWD, the firmware takes it as a keyboard event;
// 0xB007 reboots into BOOTSEL, 0x0857 restarts (for builds without a console).
volatile uint32_t dg_swd_key;

static int raw_key(int *pressed, unsigned char *key) {
    const uint32_t swd = dg_swd_key;
    if (swd == 0xB007 || swd == 0x0857) {
        dg_swd_key = 0;
        platform_reboot(swd == 0xB007);
    }
    if (swd) {
        dg_swd_key = 0;
        *pressed = (swd & 0x100) != 0;
        *key = (unsigned char)swd;
        return 1;
    }
    frank_watchdog_feed();
    console_poll();
    input_poll();
    frank_key_t ev;
    while (frank_input_key(&ev)) {  // USB and PS/2 keyboards: HID usages
        uint8_t u = ev.key;
        if (u >= 0xE4 && u <= 0xE6) u -= 4;  // right Ctrl, Shift, Alt as the left
        const unsigned char k = hid_to_doomkey(u);
        if (!k) continue;
        *pressed = ev.down;
        *key = k;
        return 1;
    }
    return synth_pop(pressed, key);
}

int DG_GetKey(int* pressed, unsigned char* key) {
    mouse_tick();
    pad_game_tick();

    while (raw_key(pressed, key)) {
        if (in_game && *key == KEY_F12) {
            if (*pressed) settings_requested = true;
            continue;
        }
        if (*pressed) keys_down[*key >> 5] |= 1u << (*key & 31);
        else keys_down[*key >> 5] &= ~(1u << (*key & 31));
        return 1;
    }
    return 0;
}

// I_StartTic, after the engine's events: the F12 settings window
void I_PicoSoundReopen(void);  // src/pico/i_picosound.c

void DG_CheckSettings(void) {
    if (!settings_requested) return;
    settings_requested = false;
    const uint32_t t0 = to_ms_since_boot(get_absolute_time());
    pad_post_joystick(0, 0, 0, 0, 0);  // nothing held while the game waits
    pad_joy_sent = false;
    // the menu over the paused game (src/idt_ui.c): the engines' memory is
    // put aside meanwhile, the sound stops with the game
    const bool quit = idt_ui_ingame();
    if (quit) I_Quit();  // saves the config, back to the WAD list (restarts)
    paused_ms += to_ms_since_boot(get_absolute_time()) - t0;
    // back to the game: its last frame and its whole palette, in one flip
    fui_wait_back();
    memcpy(fui_back(), fui_front(), FUI_W * FUI_H);
    for (int i = 0; i < 256; i++)
        graphics_stage_palette((uint8_t)i, (uint32_t)colors[i].r << 16 | (uint32_t)colors[i].g << 8 | colors[i].b);
    palette_changed = false;
    fui_game_frame(true);
    // the keys the menus saw are not the game's; the engine gets its
    // key-ups and an idle mouse; the pad's keys are released by the context change
    frank_key_t ev;
    while (frank_input_key(&ev)) {}
    synth_rd = synth_wr;
    for (int k = 0; k < 256; k++)
        if (keys_down[k >> 5] & (1u << (k & 31))) {
            keys_down[k >> 5] &= ~(1u << (k & 31));
            synth_key(0, k);
        }
    DG_PostMouse(0, 0, 0, 0);
    mouse_prev_buttons = 0;
}

void DG_SetWindowTitle(const char * title) {
}

// I_System implementations

void I_Error(const char *error, ...) {
    va_list argptr;
    va_start(argptr, error);
    vprintf(error, argptr);
    va_end(argptr);
    printf("\n");
    for (;;) {  // the message stays on the console; ~RST~ still works
        frank_watchdog_feed();
        frank_console_poll(NULL, NULL);
        sleep_ms(10);
    }
}

void *I_Realloc(void *ptr, size_t size) {
    void *new_ptr = psram_realloc(ptr, size);
    if (size != 0 && new_ptr == NULL) {
        I_Error("I_Realloc: failed on reallocation of %zu bytes", size);
    }
    return new_ptr;
}

// Exit function list — called by I_Quit before reboot
#define MAX_EXIT_FUNCS 16
static void (*exit_funcs[MAX_EXIT_FUNCS])(void);
static int num_exit_funcs = 0;

void I_Quit(void) {
    // Run registered exit functions (e.g. M_SaveDefaults)
    for (int i = 0; i < num_exit_funcs; i++) {
        exit_funcs[i]();
    }
    printf("I_Quit: rebooting to WAD selector...\n");
    platform_reboot(false);  // back to the start screen
}

byte *I_ZoneBase(int *size) {
    // 6MB PERM pool: try 5MB zone first, fall back
    *size = 5 * 1024 * 1024; // 5MB PSRAM for zone (Strife+voices needs more)
    void *ptr = psram_malloc(*size);

    if (!ptr) {
        *size = 4 * 1024 * 1024;
        ptr = psram_malloc(*size);
    }
    if (!ptr) {
        *size = 3 * 1024 * 1024;
        ptr = psram_malloc(*size);
    }
    printf("zone: %d KB\n", ptr ? *size / 1024 : 0);
    return (byte *)ptr;
}

void I_AtExit(void (*func)(void), boolean run_on_error) {
    if (num_exit_funcs < MAX_EXIT_FUNCS) {
        exit_funcs[num_exit_funcs++] = func;
    }
}

void I_PrintBanner(const char *msg) {
    printf("%s\n", msg);
}

void I_PrintDivider(void) {
    printf("------------------------------------------------\n");
}

void I_PrintStartupBanner(const char *gamedescription) {
    I_PrintDivider();
    printf("%s\n", gamedescription);
    I_PrintDivider();
}

boolean I_ConsoleStdout(void) {
    return true;
}

// I_Init implementation
void I_InitGraphics(void);
void I_InitTimer(void);

void I_Init(void) {
    I_InitTimer();
    I_InitGraphics();
}

// Missing I_ functions

void I_InitJoystick(void) {}
void I_BindJoystickVariables(void) {}
void I_Tactile(int on, int off, int total) {}

boolean I_GetMemoryValue(unsigned int offset, void *value, int size)
{
    return false;
}

