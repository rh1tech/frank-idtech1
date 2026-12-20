/*
 * frank-idtech1 — the menus in the firmware's flow (see idt_ui.h), and the
 * settings they show: frank-idtech1 2.x's F12 window's, item for item.
 *
 * Over a game the menus' screen is the engines' memory (src/idt_mem.h): it
 * is put aside first, and nothing of the engines may be read or written
 * until it is back. So the settings that live in an engine (volumes, the
 * view size, the gamepad's speeds...) are copied out before, changed as
 * copies, and written back (and put to work) after. The others (the keys,
 * the mouse, the board's ini) are the firmware's own and change at once.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "idt_ui.h"

#include <stdio.h>
#include <string.h>

#include "HDMI.h"
#include "doomkeys.h"
#include "fui.h"
#include "frank/audio.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "hid_doomkeys.h"
#include "i_video.h"
#include "idt_mem.h"
#include "psram_allocator.h"
#include "m_config.h"
#include "pico/stdlib.h"
#include "ui/browser.h"
#include "ui/browser_view.h"
#include "ui/ingame.h"
#include "ui/settings_ui.h"
#include "ui/ui_core.h"
#include "ui/welcome.h"
#include "w_wad.h"
#include "z_zone.h"

#ifndef FRANK_VERSION
#define FRANK_VERSION "?"
#endif
#define BOARD FRANK_BOARD_ID

/* src/doomgeneric_rp2350.c, src/pico/i_picosound.c, src/common/m_controls.c */
extern int mouse_invert_y, mouse_novert, master_volume;
extern int joybspeed, dclick_use;
extern int key_up, key_down, key_left, key_right, key_strafeleft, key_straferight;
extern int key_fire, key_use, key_strafe, key_speed;
extern int key_flyup, key_flydown, key_flycenter, key_lookup, key_lookdown, key_lookcenter;
extern int key_invleft, key_invright, key_useartifact, key_jump;
extern int key_usehealth, key_invquery, key_mission, key_invuse, key_invdrop;
extern int key_prevweapon, key_nextweapon, key_map_toggle, key_pause;
extern int key_weapon1, key_weapon2, key_weapon3, key_weapon4;
extern int key_weapon5, key_weapon6, key_weapon7, key_weapon8;
extern int mousebfire, mousebstrafe, mousebforward, mousebspeed, mousebuse, mousebbackward;
extern int mousebjump, mousebprevweapon, mousebnextweapon;
extern int mousebinvleft, mousebinvright, mousebuseartifact;
extern int active_game;   /* 0 doom, 1 heretic, 2 hexen, 3 strife */
extern int mouse_invert_x, mouse_scale, mouse_threshold;
extern float mouse_acceleration;
extern int audio_stereo, show_fps, keyboard_layout;
extern int gamepad_dead_zone, gamepad_invert_look, gamepad_swap_sticks;
extern int key_arti_quartz, key_arti_urn, key_arti_bomb, key_arti_tome, key_arti_ring;
extern int key_arti_chaosdevice, key_arti_shadowsphere, key_arti_wings, key_arti_torch, key_arti_morph;
extern int key_arti_all, key_arti_health, key_arti_poisonbag, key_arti_blastradius;
extern int key_arti_teleport, key_arti_teleportother, key_arti_egg, key_arti_invulnerability;
extern int key_map_zoomin, key_map_zoomout, key_map_maxzoom, key_map_follow, key_map_grid;
extern int key_map_mark, key_map_clearmark;
extern int key_menu_help, key_menu_save, key_menu_load, key_menu_volume, key_menu_detail;
extern int key_menu_qsave, key_menu_endgame, key_menu_messages, key_menu_qload, key_menu_quit;
extern int key_menu_gamma, key_menu_incscreen, key_menu_decscreen;
extern int joybfire, joybuse, joybstrafe, joybstrafeleft, joybstraferight, joybprevweapon;
extern int joybnextweapon, joybautomap, joybjump, joybuseartifact, joybinvleft, joybinvright;
extern int joybflyup, joybflydown, joybflycenter;
extern const char *dg_current_wad;   /* src/doomgeneric_rp2350.c */

#define ALWAYS_RUN 29       /* joyb_speed >= the joystick buttons: always run */
#define JB_RUN_DEFAULT 6    /* LT, src/common/m_controls.c */
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static bool in_game;        /* the settings over a game, not the launcher's */
static bool changed;        /* something to save on the way out */
static bool restart_asked;  /* new clocks: from a fresh start */

/* ---- the engine's settings, as copies while the menus are shown ---- */

enum { EV_SFX, EV_MUSIC, EV_VOICE, EV_CHANNELS, EV_SENS, EV_SCREEN, EV_DETAIL, EV_MESSAGES, EV_TALK, EV_ANALOG,
       EV_JTURN, EV_JMOVE, EV_JLOOK, EV_COUNT };
static fs_glue_t glue;               /* the active game's, copied (it is in the engine too) */
static bool have_glue;
static int ev_val[EV_COUNT];
static uint32_t ev_dirty;
static int gamma_val, gamma_was;

static int *ev_ptr(int e) {
    switch (e) {
    case EV_SFX: return glue.sfx_volume;
    case EV_MUSIC: return glue.music_volume;
    case EV_VOICE: return glue.voice_volume;
    case EV_CHANNELS: return glue.snd_channels;
    case EV_SENS: return glue.mouse_sensitivity;
    case EV_SCREEN: return glue.screenblocks;
    case EV_DETAIL: return glue.detail;
    case EV_MESSAGES: return glue.messages;
    case EV_TALK: return glue.show_talk;
    case EV_ANALOG: return glue.use_analog;
    case EV_JTURN: return glue.joy_turn;
    case EV_JMOVE: return glue.joy_move;
    case EV_JLOOK: return glue.joy_look;
    default: return NULL;
    }
}

/* before the engines' memory goes */
static void ev_snapshot(void) {
    const fs_glue_t *g = fs_glue_active();
    have_glue = g != NULL;
    if (g) glue = *g;
    for (int e = 0; e < EV_COUNT; e++) ev_val[e] = have_glue && ev_ptr(e) ? *ev_ptr(e) : 0;
    ev_dirty = 0;
    gamma_val = gamma_was = usegamma;
}

/* after it is back: the changed ones written and put to work */
static void ev_apply(void) {
    if (!have_glue) return;
    for (int e = 0; e < EV_COUNT; e++)
        if ((ev_dirty >> e & 1) && ev_ptr(e)) *ev_ptr(e) = ev_val[e];
    if (ev_dirty & (1u << EV_SFX)) glue.apply_sfx();
    if (ev_dirty & (1u << EV_MUSIC)) glue.apply_music();
    if ((ev_dirty & (1u << EV_VOICE)) && glue.apply_voice) glue.apply_voice();
    if (ev_dirty & (1u << EV_SCREEN | 1u << EV_DETAIL)) glue.apply_screen();
    if (gamma_val != gamma_was) {
        usegamma = gamma_val;
        I_SetPalette((byte *)W_CacheLumpName("PLAYPAL", PU_CACHE));
    }
    if (ev_dirty || gamma_val != gamma_was) changed = true;
    ev_dirty = 0;
}

static int ev_get(int e) { return ev_val[e]; }
static void ev_set(int e, int v) {
    ev_val[e] = v;
    ev_dirty |= 1u << e;
}
#define EV_ACCESS(name, e) \
    static int get_##name(void) { return ev_get(e); } \
    static void set_##name(int v) { ev_set(e, v); }
EV_ACCESS(sfx, EV_SFX)
EV_ACCESS(music, EV_MUSIC)
EV_ACCESS(voice, EV_VOICE)
EV_ACCESS(channels, EV_CHANNELS)
EV_ACCESS(sens, EV_SENS)
EV_ACCESS(screen, EV_SCREEN)
EV_ACCESS(detail, EV_DETAIL)
EV_ACCESS(messages, EV_MESSAGES)
EV_ACCESS(talk, EV_TALK)
EV_ACCESS(analog, EV_ANALOG)
EV_ACCESS(jturn, EV_JTURN)
EV_ACCESS(jmove, EV_JMOVE)
EV_ACCESS(jlook, EV_JLOOK)
static int get_gamma(void) { return gamma_val; }
static void set_gamma(int v) { gamma_val = v; }

/* which items there are */
static bool g_game(void) { return in_game; }
static bool g_doom(void) { return in_game && active_game == 0; }
static bool g_heretic(void) { return in_game && active_game == 1; }
static bool g_hexen(void) { return in_game && active_game == 2; }
static bool g_strife(void) { return in_game && active_game == 3; }
static bool g_heretic_hexen(void) { return in_game && (active_game == 1 || active_game == 2); }
static bool g_hexen_strife(void) { return in_game && (active_game == 2 || active_game == 3); }
static bool g_look(void) { return in_game && active_game != 0; }
static bool g_inventory(void) { return in_game && active_game != 0; }
static bool has_voice(void) { return in_game && glue.voice_volume; }
static bool has_detail(void) { return in_game && glue.detail; }
static bool has_messages(void) { return in_game && glue.messages; }
static bool has_talk(void) { return in_game && glue.show_talk; }
static bool has_analog(void) { return in_game && glue.use_analog; }
static bool has_jlook(void) { return in_game && glue.joy_look; }

/* ---- the firmware's own settings ---- */

static int get_run(void) { return joybspeed >= ALWAYS_RUN; }
static void set_run(int v) { joybspeed = v ? ALWAYS_RUN : JB_RUN_DEFAULT; }
static bool no_always_run(void) { return in_game && joybspeed < ALWAYS_RUN; }
static int get_accel(void) { return (int)(mouse_acceleration * 10.0f + 0.5f); }
static void set_accel(int v) { mouse_acceleration = (float)v / 10.0f; }
static int get_layout(void) { return fui_cfg.keyboard; }
static void set_layout(int v) { fui_cfg.keyboard = keyboard_layout = v; }
static int get_shift_x(void) { return fui_cfg.shift_x; }
static void set_shift_x(int v) { fui_cfg.shift_x = v; fui_cfg_apply_shift(); }
static int get_shift_y(void) { return fui_cfg.shift_y; }
static void set_shift_y(int v) { fui_cfg.shift_y = v; fui_cfg_apply_shift(); }

static bool crt_offered(void) { return graphics_crt_available(); }
static void crt_apply(void) { graphics_set_crt(fui_cfg.crt, fui_cfg.crt_strength); }
static int get_crt(void) { return fui_cfg.crt; }
static void set_crt(int v) { fui_cfg.crt = v; crt_apply(); }
static bool crt_on(void) { return crt_offered() && fui_cfg.crt != FUI_CRT_OFF; }
static int get_crt_strength(void) { return fui_cfg.crt_strength; }
static void set_crt_strength(int v) { fui_cfg.crt_strength = v; crt_apply(); }

/* the clocks: the safe ones first (the image's, 66, 66); the PSRAM's and
 * flash's tops the board's; a CPU clock its picture cannot take is not
 * offered (PIO HDMI: 252 and 504) */
static const int cpu_mhz[] = {252, 378, 504};
static const int mem_mhz[] = {66, 84, 100, 126, 168};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++)
        if (a[i] == v) return i;
    return n - 1;
}
static int get_cpu(void) { return index_of(cpu_mhz, 3, fui_cfg.cpu_mhz); }
static void set_cpu(int v) { fui_cfg.cpu_mhz = cpu_mhz[v]; }
static bool cpu_ok(int v) { return fui_cfg_fit_cpu(cpu_mhz[v]) == cpu_mhz[v]; }
static int get_psram(void) { return index_of(mem_mhz, 5, fui_cfg.psram_mhz); }
static void set_psram(int v) { fui_cfg.psram_mhz = mem_mhz[v]; }
static bool psram_ok(int v) { return mem_mhz[v] <= fui_cfg_psram_top(); }
static int get_flash(void) { return index_of(mem_mhz, 5, fui_cfg.flash_mhz); }
static void set_flash(int v) { fui_cfg.flash_mhz = mem_mhz[v]; }
static bool flash_ok(int v) { return mem_mhz[v] <= fui_cfg_flash_top(); }
static bool cpu_changeable(void) { return !IDTECH_CPU_FIXED; }
static void reset_clocks(void) { fui_cfg_default_clocks(); }
static void set_audio(int v) { fui_cfg.audio = v; }
/* the outputs this board has. The HAT by its board file, not by asking the
 * bus: its I2C pins may be the PS/2 port (Z0), probed while it runs. */
static bool audio_ok(int v) {
    switch (v) {
    case FUI_AUDIO_ANALOG: return true;
    case FUI_AUDIO_HDMI: return frank_audio_available(FRANK_AUDIO_HDMI);
    case FUI_AUDIO_SPEAKER: return frank_audio_available(FRANK_AUDIO_SPEAKER);
    case FUI_AUDIO_HEADPHONES: return frank_audio_available(FRANK_AUDIO_HEADPHONES);
#ifdef FRANK_HAS_AUDIO_HAT
    case FUI_AUDIO_HAT: return true;
#endif
    default: return false;
    }
}
/* an output this image has not (HDMI on a VGA or composite image, the card's
 * ini written by the HDMI one) shows as AUTO, which is what plays; the ini
 * keeps it until another is chosen */
static int get_audio(void) { return audio_ok(fui_cfg.audio) ? fui_cfg.audio : FUI_AUDIO_ANALOG; }
static bool is_composite(void) { return !strcmp(frank_video_backend(), "composite"); }
static int get_tv(void) { return fui_cfg.tv_pal; }
static void set_tv(int v) { fui_cfg.tv_pal = v; }

/* start at boot: over a game, this WAD or not; in the launcher, any found */
static const idt_wad_t *found[16];
static int nfound;
static const char *boot_names[17];
static int get_autostart(void) {
    if (in_game) return dg_current_wad[0] && !strcmp(fui_cfg.autostart, dg_current_wad);
    for (int i = 0; i < nfound; i++)
        if (!strcmp(fui_cfg.autostart, found[i]->file)) return i + 1;
    return 0;
}
static void set_autostart(int v) {
    const char *f = in_game ? (v ? dg_current_wad : "") : v ? found[v - 1]->file : "";
    snprintf(fui_cfg.autostart, sizeof fui_cfg.autostart, "%s", f);
}
static bool launcher_only(void) { return !in_game; }

static const char *version_text(void) {
    static char buf[48];
    snprintf(buf, sizeof buf, "v%s  \xC2\xB7  %s", FRANK_VERSION, BOARD);
    return buf;
}
static const char *clocks_text(void) {
    static char buf[48];
    const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    snprintf(buf, sizeof buf, "%u / %u / %u MHz", sys, m1 ? sys / m1 : 0, m0 ? sys / m0 : 0);
    return buf;
}

/* ---- the items ---- */

static const char *const gamma_opts[] = {"Off", "Level 1", "Level 2", "Level 3", "Level 4"};
static const char *const detail_opts[] = {"High", "Low"};
static const char *const mouseb_opts[] = {"None", "Left", "Right", "Middle"};
static const char *const joyb_opts[] = {"None", "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3"};
static const char *const stereo_opts[] = {"Stereo", "Swapped", "Mono"};
static const char *const layout_opts[] = {"US", "UK", "German", "French"};
static const char *const cpu_opts[] = {"252 MHz", "378 MHz", "504 MHz"};
static const char *const audio_opts[] = {"Board", "HDMI", "Speaker", "Headphones", "HAT"};
static const char *const tv_opts[] = {"NTSC", "PAL"};
static const char *const mem_opts[] = {"66 MHz", "84 MHz", "100 MHz", "126 MHz", "168 MHz"};
static const char *const crt_opts[] = {"Off", "Scanlines", "Aperture grille"};

#define KEY(l, v, vis) {l, SI_KEY, .var = &v, .visible = vis, .help = "Enter or A, then the new key. Esc cancels."}
#define MOUSEB(l, v, vis) {l, SI_RADIO, -1, 2, mouseb_opts, vis, .var = &v, .help = "The mouse button for this."}
#define JOYB(l, v, vis) {l, SI_RADIO, -1, 9, joyb_opts, vis, .var = &v, \
                         .help = "The pad's button for this (an Xbox pad's names)."}
#define CLOCK_HELP " From the next start (the board restarts on leaving Settings). A start that hangs comes back at 252 / 66 / 66."

static const si_item_t picture[] = {
    {"CRT effect", SI_RADIO, 0, 2, crt_opts, crt_offered, .get = get_crt, .set = set_crt,
     .help = "A tube TV's look on the game: dark lines between the picture's lines, and with the grille its red, "
             "green and blue stripes. HDMI on the HSTX boards."},
    {"Scanlines", SI_INT, 0, 10, .visible = crt_on, .get = get_crt_strength, .set = set_crt_strength,
     .help = "How dark the lines between the picture's lines are."},
    {"Screen size", SI_INT, 3, 11, .visible = g_game, .get = get_screen, .set = set_screen,
     .help = "The view's size, as in the game's options."},
    {"Detail", SI_RADIO, 0, 1, detail_opts, has_detail, .get = get_detail, .set = set_detail,
     .help = "Low: half the detail across, faster."},
    {"Gamma", SI_RADIO, 0, 4, gamma_opts, g_game, .get = get_gamma, .set = set_gamma,
     .help = "Brightness (F11 in the game)."},
    {"Messages", SI_BOOL, .visible = has_messages, .get = get_messages, .set = set_messages,
     .help = "Pickup and other messages."},
    {"Dialogue text", SI_BOOL, .visible = has_talk, .get = get_talk, .set = set_talk,
     .help = "The text of what people say."},
    {"FPS counter", SI_BOOL, .var = &show_fps, .help = "Frames a second, top right."},
    {"Shift across", SI_INT, -32, 32, .get = get_shift_x, .set = set_shift_x,
     .help = "Moves the game's picture, for a TV that cuts its edges off."},
    {"Shift down", SI_INT, -32, 32, .get = get_shift_y, .set = set_shift_y, .help = "Moves the game's picture up or down."},
    {"TV system", SI_RADIO, 0, 1, tv_opts, is_composite, .get = get_tv, .set = set_tv,
     .help = "Composite: the TV's colour system. From the next start."},
};

static const si_item_t sound[] = {
    {"Output", SI_RADIO, 0, 4, audio_opts, NULL, audio_ok, .get = get_audio, .set = set_audio,
     .help = "Board: its DAC, a HAT or PWM (the picture plain DVI). HDMI: in the cable. Speaker, Headphones: the "
             "board's codec. From leaving the menu. DEL held at power-on: Board."},
    {"Master volume", SI_INT, 0, 16, .visible = g_game, .var = &master_volume, .help = "Everything the board plays."},
    {"Effects volume", SI_INT, 0, 15, .visible = g_game, .get = get_sfx, .set = set_sfx, .help = "The sound effects."},
    {"Music volume", SI_INT, 0, 15, .visible = g_game, .get = get_music, .set = set_music, .help = "The OPL music."},
    {"Voice volume", SI_INT, 0, 15, .visible = has_voice, .get = get_voice, .set = set_voice,
     .help = "Strife's spoken dialogue."},
    {"Channels", SI_INT, 1, 16, .visible = g_game, .get = get_channels, .set = set_channels,
     .help = "Sounds that play at once. From the next game start."},
    {"Stereo", SI_RADIO, 0, 2, stereo_opts, g_game, .var = &audio_stereo,
     .help = "Swapped: left and right change places. Mono: both the same."},
};

static const si_item_t controls[] = {
    {"Keyboard layout", SI_RADIO, 0, 3, layout_opts, NULL, .get = get_layout, .set = set_layout,
     .help = "The keyboard's layout (the digit row stays digits)."},
    {"Always run", SI_BOOL, .visible = g_game, .get = get_run, .set = set_run, .help = "Shift then walks."},
    {"Double-click use", SI_BOOL, .visible = g_game, .var = &dclick_use,
     .help = "A double click of forward or strafe uses."},
    {"Mouse speed", SI_INT, 0, 9, .visible = g_game, .get = get_sens, .set = set_sens,
     .help = "The game's mouse sensitivity."},
    {"Mouse scale", SI_INT, 1, 8, .visible = g_game, .var = &mouse_scale,
     .help = "Mouse counts a game unit: for a mouse too fast or too slow at any speed."},
    {"Acceleration", SI_INT, 10, 40, .visible = g_game, .get = get_accel, .set = set_accel,
     .help = "Fast movements count more: 10 is off, 20 doubles them."},
    {"Acceleration from", SI_INT, 0, 32, .visible = g_game, .var = &mouse_threshold,
     .help = "How fast the mouse moves before it accelerates."},
    {"Invert mouse X", SI_BOOL, .visible = g_game, .var = &mouse_invert_x, .help = "Turn the other way."},
    {"Invert mouse Y", SI_BOOL, .visible = g_game, .var = &mouse_invert_y, .help = "Pull back to walk forward."},
    {"Mouse only turns", SI_BOOL, .visible = g_game, .var = &mouse_novert,
     .help = "Forward and back mouse movement ignored."},
};

static const si_item_t pad[] = {
    {"Analog sticks", SI_BOOL, .visible = has_analog, .get = get_analog, .set = set_analog,
     .help = "Off: the sticks act as the D-pad."},
    {"Turn speed", SI_INT, 0, 20, .visible = g_game, .get = get_jturn, .set = set_jturn,
     .help = "The right stick, left and right."},
    {"Move speed", SI_INT, 0, 20, .visible = g_game, .get = get_jmove, .set = set_jmove, .help = "The left stick."},
    {"Look speed", SI_INT, 0, 20, .visible = has_jlook, .get = get_jlook, .set = set_jlook,
     .help = "The right stick, up and down."},
    {"Dead zone", SI_INT, 0, 50, .visible = g_game, .var = &gamepad_dead_zone,
     .help = "Percent of the stick's travel that does nothing."},
    {"Invert look", SI_BOOL, .visible = g_look, .var = &gamepad_invert_look, .help = "Push up to look down."},
    {"Swap sticks", SI_BOOL, .visible = g_game, .var = &gamepad_swap_sticks, .help = "The left stick turns, the right strafes."},
    JOYB("Fire", joybfire, g_game),
    JOYB("Use", joybuse, g_game),
    JOYB("Run", joybspeed, no_always_run),
    JOYB("Strafe on", joybstrafe, g_game),
    JOYB("Strafe left", joybstrafeleft, g_game),
    JOYB("Strafe right", joybstraferight, g_game),
    JOYB("Previous weapon", joybprevweapon, g_game),
    JOYB("Next weapon", joybnextweapon, g_game),
    JOYB("Automap", joybautomap, g_game),
    JOYB("Jump", joybjump, g_hexen_strife),
    JOYB("Use artifact", joybuseartifact, g_heretic_hexen),
    JOYB("Inventory left", joybinvleft, g_heretic_hexen),
    JOYB("Inventory right", joybinvright, g_heretic_hexen),
    JOYB("Fly up", joybflyup, g_heretic_hexen),
    JOYB("Fly down", joybflydown, g_heretic_hexen),
    JOYB("Fly centre", joybflycenter, g_heretic_hexen),
};

static const si_item_t keys[] = {
    KEY("Forward", key_up, NULL),
    KEY("Backward", key_down, NULL),
    KEY("Turn left", key_left, NULL),
    KEY("Turn right", key_right, NULL),
    KEY("Strafe left", key_strafeleft, NULL),
    KEY("Strafe right", key_straferight, NULL),
    KEY("Fire", key_fire, NULL),
    KEY("Use", key_use, NULL),
    KEY("Strafe on", key_strafe, NULL),
    KEY("Run", key_speed, NULL),
    KEY("Jump", key_jump, g_hexen_strife),
    KEY("Fly up", key_flyup, g_heretic_hexen),
    KEY("Fly down", key_flydown, g_heretic_hexen),
    KEY("Fly centre", key_flycenter, g_heretic_hexen),
    KEY("Look up", key_lookup, g_look),
    KEY("Look down", key_lookdown, g_look),
    KEY("Look centre", key_lookcenter, g_heretic_hexen),
    KEY("Inventory left", key_invleft, g_inventory),
    KEY("Inventory right", key_invright, g_inventory),
    KEY("Use artifact", key_useartifact, g_heretic_hexen),
    KEY("Use item", key_invuse, g_strife),
    KEY("Drop item", key_invdrop, g_strife),
    KEY("Use health", key_usehealth, g_strife),
    KEY("Inventory query", key_invquery, g_strife),
    KEY("Mission", key_mission, g_strife),
    KEY("Previous weapon", key_prevweapon, NULL),
    KEY("Next weapon", key_nextweapon, NULL),
    KEY("Weapon 1", key_weapon1, NULL),
    KEY("Weapon 2", key_weapon2, NULL),
    KEY("Weapon 3", key_weapon3, NULL),
    KEY("Weapon 4", key_weapon4, NULL),
    KEY("Weapon 5", key_weapon5, NULL),
    KEY("Weapon 6", key_weapon6, NULL),
    KEY("Weapon 7", key_weapon7, NULL),
    KEY("Weapon 8", key_weapon8, g_doom),
    KEY("Pause", key_pause, NULL),
};

static const si_item_t arti[] = {
    KEY("Quartz flask", key_arti_quartz, g_heretic),
    KEY("Mystic urn", key_arti_urn, g_heretic),
    KEY("Time bomb", key_arti_bomb, g_heretic),
    KEY("Tome of power", key_arti_tome, g_heretic),
    KEY("Ring of invincibility", key_arti_ring, g_heretic),
    KEY("Chaos device", key_arti_chaosdevice, g_heretic),
    KEY("Shadowsphere", key_arti_shadowsphere, g_heretic),
    KEY("Wings of wrath", key_arti_wings, g_heretic),
    KEY("Torch", key_arti_torch, g_heretic),
    KEY("Morph ovum", key_arti_morph, g_heretic),
    KEY("Use all", key_arti_all, g_hexen),
    KEY("Quartz flask", key_arti_health, g_hexen),
    KEY("Flechette", key_arti_poisonbag, g_hexen),
    KEY("Disc of repulsion", key_arti_blastradius, g_hexen),
    KEY("Chaos device", key_arti_teleport, g_hexen),
    KEY("Banishment device", key_arti_teleportother, g_hexen),
    KEY("Porkalator", key_arti_egg, g_hexen),
    KEY("Icon of the defender", key_arti_invulnerability, g_hexen),
};

static const si_item_t mapkeys[] = {
    KEY("Automap", key_map_toggle, NULL),
    KEY("Zoom in", key_map_zoomin, NULL),
    KEY("Zoom out", key_map_zoomout, NULL),
    KEY("Whole map", key_map_maxzoom, NULL),
    KEY("Follow", key_map_follow, NULL),
    KEY("Grid", key_map_grid, NULL),
    KEY("Mark", key_map_mark, NULL),
    KEY("Clear marks", key_map_clearmark, NULL),
};

static const si_item_t menukeys[] = {
    KEY("Help", key_menu_help, NULL),
    KEY("Save game", key_menu_save, NULL),
    KEY("Load game", key_menu_load, NULL),
    KEY("Volume", key_menu_volume, NULL),
    KEY("Detail", key_menu_detail, g_doom),
    KEY("Quick save", key_menu_qsave, NULL),
    KEY("End game", key_menu_endgame, NULL),
    KEY("Messages", key_menu_messages, NULL),
    KEY("Quick load", key_menu_qload, NULL),
    KEY("Quit", key_menu_quit, NULL),
    KEY("Gamma", key_menu_gamma, NULL),
    KEY("Bigger view", key_menu_incscreen, NULL),
    KEY("Smaller view", key_menu_decscreen, NULL),
};

static const si_item_t mouseb[] = {
    MOUSEB("Fire", mousebfire, NULL),
    MOUSEB("Strafe on", mousebstrafe, NULL),
    MOUSEB("Forward", mousebforward, NULL),
    MOUSEB("Backward", mousebbackward, NULL),
    MOUSEB("Run", mousebspeed, NULL),
    MOUSEB("Use", mousebuse, NULL),
    MOUSEB("Jump", mousebjump, g_hexen_strife),
    MOUSEB("Previous weapon", mousebprevweapon, NULL),
    MOUSEB("Next weapon", mousebnextweapon, NULL),
    MOUSEB("Inventory left", mousebinvleft, g_heretic_hexen),
    MOUSEB("Inventory right", mousebinvright, g_heretic_hexen),
    MOUSEB("Use artifact", mousebuseartifact, g_heretic_hexen),
};

static si_item_t system_items[] = {
    {"CPU clock", SI_RADIO, 0, 2, cpu_opts, cpu_changeable, cpu_ok, .get = get_cpu, .set = set_cpu,
     .help = "The processor's speed (504 by default)." CLOCK_HELP},
    {"PSRAM clock", SI_RADIO, 0, 4, mem_opts, NULL, psram_ok, .get = get_psram, .set = set_psram,
     .help = "At most: the games' memory (126 by default)." CLOCK_HELP},
    {"Flash clock", SI_RADIO, 0, 4, mem_opts, NULL, flash_ok, .get = get_flash, .set = set_flash,
     .help = "At most: the firmware's memory (126 by default)." CLOCK_HELP},
    {"Default clocks", SI_ACTION, .run = reset_clocks, .help = "504 / 126 / 126 MHz from the next start."},
    {"Welcome screen", SI_BOOL, .var = &fui_cfg.welcome, .help = "The title with the fire when the board starts."},
    {"Start at boot", SI_BOOL, .visible = g_game, .get = get_autostart, .set = set_autostart,
     .help = "This WAD starts by itself at boot; a button in its first 3 seconds shows the list."},
    {"Start at boot", SI_RADIO, 0, 0, boot_names, launcher_only, .get = get_autostart, .set = set_autostart,
     .help = "A WAD that starts by itself at boot; a button in its first 3 seconds shows the list."},
    {"Clocks now", SI_INFO, .text = clocks_text, .help = "CPU, PSRAM and flash, as they run."},
    {"Version", SI_INFO, .text = version_text,
     .help = "frank-idtech1: DOOM, Heretic, Hexen and Strife for the FRANK boards. rh1.tech"},
};

static const si_cat_t cats[] = {
    {"Picture", picture, COUNT(picture), NULL},
    {"Sound", sound, COUNT(sound), NULL},
    {"Controls", controls, COUNT(controls), NULL},
    {"Gamepad", pad, COUNT(pad), g_game},
    {"Keys", keys, COUNT(keys), g_game},
    {"Artifact keys", arti, COUNT(arti), g_heretic_hexen},
    {"Automap keys", mapkeys, COUNT(mapkeys), g_game},
    {"Menu keys", menukeys, COUNT(menukeys), g_game},
    {"Mouse buttons", mouseb, COUNT(mouseb), g_game},
    {"System", system_items, COUNT(system_items), NULL},
};

/* ---- keys ---- */

static const char *key_name(int key) {
    static const struct { int key; const char *name; } names[] = KEY_NAMES_ARRAY;
    static char buf[8];
    if (key == 0) return "---";
    for (int i = 0; i < COUNT(names); i++)
        if (names[i].key == key) return names[i].name;
    if (key > 32 && key < 127) snprintf(buf, sizeof buf, "%c", key >= 'a' && key <= 'z' ? key - 32 : key);
    else snprintf(buf, sizeof buf, "#%d", key);
    return buf;
}

static int key_from_hid(int hid) { return hid_to_doomkey((uint8_t)hid); }

/* a new key for it; whoever had it gets its old one */
static void bind(const si_item_t *it, int key) {
    static const struct { const si_item_t *items; int n; } pages[] = {
        {keys, COUNT(keys)}, {arti, COUNT(arti)}, {mapkeys, COUNT(mapkeys)}, {menukeys, COUNT(menukeys)},
    };
    const int old = *it->var;
    for (int p = 0; p < COUNT(pages); p++)
        for (int i = 0; i < pages[p].n; i++) {
            const si_item_t *o = &pages[p].items[i];
            if (o != it && (!o->visible || o->visible()) && *o->var == key) *o->var = old;
        }
    *it->var = key;
    changed = true;
}

/* ---- the settings screen ---- */

static void run_settings(void) {
    const int cpu = fui_cfg.cpu_mhz, psram = fui_cfg.psram_mhz, flash = fui_cfg.flash_mhz, tv = fui_cfg.tv_pal;
    for (int i = 0; i < COUNT(system_items); i++)   /* the launcher's choice of WADs */
        if (system_items[i].opts == boot_names) system_items[i].hi = nfound;
    boot_names[0] = "Off";
    for (int i = 0; i < nfound; i++) boot_names[i + 1] = found[i]->label;
    static const settings_ui_ctx_t ctx = {
        .board = BOARD, .version = FRANK_VERSION, .cats = cats, .ncats = COUNT(cats),
        .key_name = key_name, .key_from_hid = key_from_hid, .bind = bind,
    };
    changed = true;   /* the firmware's own items change in place: saved either way */
    settings_ui_run(&ctx);
    if (fui_cfg.cpu_mhz != cpu || fui_cfg.psram_mhz != psram || fui_cfg.flash_mhz != flash || fui_cfg.tv_pal != tv)
        restart_asked = true;
    if (!in_game) {
        fui_cfg_save();
        if (restart_asked) {
            printf("settings: new clocks, restarting\n");
            frank_reboot_clean(false);
        }
    }
}

/* ---- the launcher ---- */

void idt_ui_init(void) {
    psram_mark_session();   /* the launcher's screens, art and lump buffer from here */
    ui_init();
    idt_inject_init();
}

static void screen_on(void) {
    if (!graphics_set_ui(true)) printf("menus: no 640x480 on this output\n");
}

const idt_wad_t *idt_ui_launcher(const char *notice) {
    in_game = false;
    nfound = idt_wads_scan(found, COUNT(found));
    screen_on();
    if (!nfound)
        idt_ui_error("NO WAD FOUND", "Put an IWAD (doom2.wad, heretic.wad, hexen.wad, strife1.wad...)",
                     "in / or in /idtech1 on the card.", "Restart once the WAD is there");
    fui_cfg_boot_ok();   /* the menus are up: the clocks work */
    if (fui_cfg.welcome) welcome_run(BOARD, FRANK_VERSION, clocks_text());
    int sel = get_autostart() - 1;
    bool autostart = sel >= 0;
    if (sel < 0) sel = 0;
    for (;;) {
        const browser_result_t r = browser_run(found, nfound, &sel, autostart, notice, BOARD, FRANK_VERSION);
        autostart = false;
        if (r == BROWSER_PLAY) break;
        run_settings();
    }
    /* the screen goes, the game block becomes the engines' again, and the
     * PSRAM the launcher took the game's */
    graphics_set_ui(false);
    idt_mem_game_fresh();
    ui_set_buffers(NULL, NULL);
    psram_restore_session();
    return found[sel];
}

void idt_ui_error(const char *title, const char *line1, const char *line2, const char *hint) {
    printf("%s: %s %s\n", title, line1, line2 ? line2 : "");
    screen_on();
    theme_load_palette();
    gfx_target(ui_back);
    bv_draw_page(BOARD, FRANK_VERSION);
    static const uint8_t accent_rows[PIX_H] = {RAMP_ACCENT + 15, RAMP_ACCENT + 15, RAMP_ACCENT + 15,
                                               RAMP_ACCENT + 14, RAMP_ACCENT + 13, RAMP_ACCENT + 12,
                                               RAMP_ACCENT + 11};
    pix_draw_center(GFX_W / 2, 150, title, 4, 0, accent_rows, C_BLACK);
    text_draw_center(&font_body, GFX_W / 2, 230, line1, RAMP_TEXT);
    if (line2) text_draw_center(&font_body, GFX_W / 2, 256, line2, RAMP_TEXT);
    if (hint) text_draw_center(&font_small, GFX_W / 2, UI_FOOTER_Y + 30, hint, RAMP_CHROME);
    gfx_target(NULL);
    ui_show(0);
    ui_present();
    ui_fade_in(12);
    for (;;) ui_hal_wait_vblank();
}

/* ---- over a game ---- */

bool idt_ui_ingame(void) {
    in_game = true;
    nfound = 0;
    ev_snapshot();
    /* the paused picture and its colours, before the menus take the screen */
    static uint8_t rgb[256][3];
    for (int i = 0; i < 256; i++) rgb[i][0] = colors[i].r, rgb[i][1] = colors[i].g, rgb[i][2] = colors[i].b;
    const int audio = fui_cfg.audio;
    /* the screens' layers from the zone (mostly lumps cached, given up for
     * them and read again after), back to it after */
    extern int z_malloc_may_fail;
    z_malloc_may_fail = 1;
    uint8_t *bg = Z_Malloc(640 * 480, PU_STATIC, NULL), *back = bg ? Z_Malloc(640 * 480, PU_STATIC, NULL) : NULL;
    z_malloc_may_fail = 0;
    if (!back) {
        if (bg) Z_Free(bg);
        printf("menus: the zone has no room for them\n");
        return false;
    }
    ui_set_buffers(bg, back);
    if (!idt_mem_game_out()) {
        Z_Free(back);
        Z_Free(bg);
        printf("menus: no PSRAM to put the game aside\n");
        return false;
    }
    bool quit = false;
    if (graphics_set_ui(true)) {
        const idt_wad_t *w = idt_wad_find(dg_current_wad);
        const char *title = w ? w->label : dg_current_wad;
        const ingame_ctx_t ic = {.shot = fui_front(), .rgb = (const uint8_t (*)[3])rgb, .title = title};
        for (;;) {
            const ig_result_t r = ingame_menu(&ic);
            if (r != IG_SETTINGS) {
                quit = r == IG_QUIT;
                break;
            }
            run_settings();
        }
        graphics_set_ui(false);
    }
    idt_mem_game_in();
    ui_set_buffers(NULL, NULL);
    Z_Free(back);
    Z_Free(bg);
    /* the engine's memory is back: its settings, saved with the board's */
    ev_apply();
    if (changed) {
        M_SaveDefaults();
        fui_cfg_save();
        changed = false;
    }
    if (restart_asked) {
        printf("settings: new clocks, restarting\n");
        frank_reboot_clean(false);
    }
    if (fui_cfg.audio != audio) {
        extern void I_PicoSoundReopen(void);
        I_PicoSoundReopen();
    }
    crt_apply();
    return quit;
}
