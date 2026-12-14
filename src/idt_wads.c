/*
 * frank-idtech1 — the WADs the firmware knows (see idt_wads.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "idt_wads.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "ff.h"
#include "frank/platform.h"
#include "ui/ui_hal.h"

static const idt_wad_t wads[] = {
    {"doom2.wad", "DOOM II", ENGINE_DOOM, "1994", "id Software",
     "Hell on Earth. The demons have come home with you: thirty-two levels through a ruined city and down "
     "into Hell itself, with the super shotgun and eight new monsters, from the Mancubus to the Arch-Vile."},
    {"doom.wad", "The Ultimate DOOM", ENGINE_DOOM, "1995", "id Software",
     "A marine alone on the moons of Mars, against the invasion from Hell: the three episodes of 1993 and "
     "a fourth, Thy Flesh Consumed."},
    {"doom1.wad", "DOOM Shareware", ENGINE_DOOM, "1993", "id Software",
     "Knee-Deep in the Dead, the first episode of DOOM, as it went round bulletin boards and floppy disks "
     "in December 1993."},
    {"plutonia.wad", "Final DOOM: Plutonia", ENGINE_DOOM, "1996", "Dario and Milo Casali",
     "The Plutonia Experiment: thirty-two hard levels of tight traps, Revenants and Arch-Viles in numbers, "
     "on DOOM II's engine."},
    {"tnt.wad", "Final DOOM: TNT", ENGINE_DOOM, "1996", "TeamTNT",
     "TNT: Evilution. A research base on a moon of Jupiter, overrun: thirty-two levels on DOOM II's "
     "engine, with music of their own."},
    {"freedoom2.wad", "Freedoom: Phase 2", ENGINE_DOOM, "2003-", "The Freedoom project",
     "Free and open content for the DOOM engine: thirty-two levels, new monsters, weapons and music, "
     "and it plays the levels made for DOOM II."},
    {"freedoom1.wad", "Freedoom: Phase 1", ENGINE_DOOM, "2003-", "The Freedoom project",
     "Four episodes of free and open content in the manner of the first DOOM."},
    {"freedm.wad", "FreeDM", ENGINE_DOOM, "2003-", "The Freedoom project",
     "Freedoom's deathmatch levels: thirty-two arenas, to explore alone here."},
    {"chex.wad", "Chex Quest", ENGINE_DOOM, "1996", "Digital Cafe",
     "DOOM from a cereal box: the Chex Warrior zorches the Flemoids out of Bazoik. Five levels, and "
     "nobody gets hurt."},
    {"hacx.wad", "HACX", ENGINE_DOOM, "1997", "Banjo Software",
     "Twitch 'n Kill: a hacker for hire against a megalomaniac's corporate armies, in a cyberpunk total "
     "conversion of DOOM II."},
    {"heretic.wad", "Heretic", ENGINE_HERETIC, "1994", "Raven Software",
     "Shadow of the Serpent Riders. Corvus, the last of the Sidhe elves, against the three Serpent "
     "Riders: DOOM's engine with magic, artifacts, flight and a look up and down. Five episodes."},
    {"heretic1.wad", "Heretic Shareware", ENGINE_HERETIC, "1994", "Raven Software",
     "City of the Damned, the first episode of Heretic."},
    {"hexen.wad", "Hexen", ENGINE_HEXEN, "1995", "Raven Software",
     "Beyond Heretic. A fighter, a cleric or a mage, through hubs of linked levels and their puzzles, "
     "against Korax, the second Serpent Rider."},
    {"hexdd.wad", "Hexen: Deathkings", ENGINE_HEXEN, "1996", "Raven Software",
     "Deathkings of the Dark Citadel: three new hubs for Hexen, and the way into the Dark Citadel."},
    {"strife1.wad", "Strife", ENGINE_STRIFE, "1996", "Rogue Entertainment",
     "Quest for the Sigil. A rebel against the Order, in towns to talk in, with quests, an inventory and "
     "spoken dialogue, on DOOM's engine."},
    {"strife0.wad", "Strife Demo", ENGINE_STRIFE, "1996", "Rogue Entertainment",
     "The first levels of Strife: Tarnhill, the sewers, the Front's base."},
};
#define N_WADS ((int)(sizeof wads / sizeof wads[0]))

static bool in_subdir[N_WADS];   /* found in /idtech1 */
static uint32_t sizes[N_WADS];

int idt_wads_scan(const idt_wad_t **out, int max) {
    int n = 0;
    for (int i = 0; i < N_WADS && n < max; i++) {
        FILINFO fi;
        char sub[48];
        snprintf(sub, sizeof sub, "idtech1/%s", wads[i].file);
        in_subdir[i] = false;
        if (f_stat(wads[i].file, &fi) == FR_OK) {
            sizes[i] = (uint32_t)fi.fsize;
            out[n++] = &wads[i];
        } else if (f_stat(sub, &fi) == FR_OK) {
            in_subdir[i] = true;
            sizes[i] = (uint32_t)fi.fsize;
            out[n++] = &wads[i];
        }
    }
    return n;
}

const idt_wad_t *idt_wad_find(const char *file) {
    for (int i = 0; i < N_WADS; i++)
        if (!strcasecmp(wads[i].file, file)) return &wads[i];
    return NULL;
}

uint32_t idt_wad_size(const idt_wad_t *w) { return sizes[w - wads]; }

const char *idt_wad_path(const idt_wad_t *w) {
    static char p[48];
    snprintf(p, sizeof p, "%s%s", in_subdir[w - wads] ? "idtech1/" : "", w->file);
    return p;
}

const char *idt_engine_name(int engine) {
    static const char *const names[] = {"DOOM", "HERETIC", "HEXEN", "STRIFE"};
    return engine >= 0 && engine < 4 ? names[engine] : "?";
}

/* ---- the colours ---- */

void idt_reduce(const uint8_t *px, int npx, const uint8_t (*pal)[3], int maxc, uint8_t map[256],
                uint32_t *out, int *n) {
    static uint32_t count[256] UI_PSRAM_BSS;
    static uint8_t idx[256] UI_PSRAM_BSS;
    memset(count, 0, sizeof count);
    for (int i = 0; i < npx; i++) count[px[i]]++;
    int used = 0;
    for (int i = 0; i < 256; i++)
        if (count[i]) idx[used++] = (uint8_t)i;
    /* boxes are runs of idx[]: split the one with the widest channel at its
     * weighted median until there are maxc */
    typedef struct { int start, end; } box_t;
    static box_t box[256] UI_PSRAM_BSS;
    int nb = used ? 1 : 0;
    box[0] = (box_t){0, used};
    while (nb < maxc) {
        int best = -1, best_range = 0, best_ch = 0;
        for (int b = 0; b < nb; b++) {
            if (box[b].end - box[b].start < 2) continue;
            for (int ch = 0; ch < 3; ch++) {
                int lo = 255, hi = 0;
                for (int k = box[b].start; k < box[b].end; k++) {
                    const int v = pal[idx[k]][ch];
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
                const int r = (hi - lo) * (ch == 1 ? 3 : 2);   /* green counts most to the eye */
                if (r > best_range) best_range = r, best = b, best_ch = ch;
            }
        }
        if (best < 0) break;
        box_t *bx = &box[best];
        /* by the channel (insertion sort: a box has at most 256 entries) */
        for (int k = bx->start + 1; k < bx->end; k++) {
            const uint8_t e = idx[k];
            int j = k - 1;
            while (j >= bx->start && pal[idx[j]][best_ch] > pal[e][best_ch]) idx[j + 1] = idx[j], j--;
            idx[j + 1] = e;
        }
        uint64_t total = 0, acc = 0;
        for (int k = bx->start; k < bx->end; k++) total += count[idx[k]];
        int cut = bx->start + 1;
        for (int k = bx->start; k < bx->end - 1; k++) {
            acc += count[idx[k]];
            cut = k + 1;
            if (acc * 2 >= total) break;
        }
        box[nb++] = (box_t){cut, bx->end};
        bx->end = cut;
    }
    memset(map, 0, 256);
    for (int b = 0; b < nb; b++) {
        uint64_t s[3] = {0, 0, 0}, w = 0;
        for (int k = box[b].start; k < box[b].end; k++) {
            const uint32_t c = count[idx[k]];
            for (int ch = 0; ch < 3; ch++) s[ch] += (uint64_t)pal[idx[k]][ch] * c;
            w += c;
            map[idx[k]] = (uint8_t)b;
        }
        if (!w) w = 1;
        out[b] = (uint32_t)(s[0] / w) << 16 | (uint32_t)(s[1] / w) << 8 | (uint32_t)(s[2] / w);
    }
    *n = nb;
}

/* ---- the title screen ---- */

#define TITLE_W 320
#define TITLE_H 200
#define LUMP_MAX (128 * 1024)

typedef struct {
    int32_t pos, size;
    char name[8];
} lump_t;

static bool read_at(FIL *f, uint32_t pos, void *buf, UINT n) {
    UINT got = 0;
    return f_lseek(f, pos) == FR_OK && f_read(f, buf, n, &got) == FR_OK && got == n;
}

/* a picture in DOOM's patch format (columns of posts) onto 320x200 */
static void draw_patch(const uint8_t *p, int32_t size, uint8_t *dst) {
    if (size < 8) return;
    const int w = (int16_t)(p[0] | p[1] << 8), h = (int16_t)(p[2] | p[3] << 8);
    if (w <= 0 || w > 1024 || h <= 0 || h > 1024 || 8 + 4 * w > size) return;
    for (int x = 0; x < w && x < TITLE_W; x++) {
        const uint8_t *o = p + 8 + 4 * x;
        int32_t ofs = (int32_t)(o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24);
        while (ofs >= 0 && ofs + 3 < size && p[ofs] != 0xFF) {
            const int top = p[ofs], len = p[ofs + 1];
            const uint8_t *s = p + ofs + 3;
            if (ofs + 3 + len > size) break;
            for (int k = 0; k < len; k++)
                if (top + k < TITLE_H) dst[(top + k) * TITLE_W + x] = s[k];
            ofs += len + 4;
        }
    }
}

bool idt_wad_title(const idt_wad_t *w, art_t *art, int maxc) {
    static uint8_t *lump;   /* PSRAM: the patch as read */
    if (!lump) lump = ui_hal_alloc(LUMP_MAX);
    FIL f;
    if (!lump || f_open(&f, idt_wad_path(w), FA_READ) != FR_OK) return false;
    bool ok = false;
    uint8_t hdr[12];
    lump_t title = {0, 0, {0}}, playpal = {0, 0, {0}};
    if (!read_at(&f, 0, hdr, 12) || memcmp(hdr + 1, "WAD", 3)) goto out;
    const uint32_t nl = hdr[4] | hdr[5] << 8 | hdr[6] << 16 | (uint32_t)hdr[7] << 24;
    const uint32_t dir = hdr[8] | hdr[9] << 8 | hdr[10] << 16 | (uint32_t)hdr[11] << 24;
    /* the directory, 256 entries a read */
    static lump_t chunk[256] UI_PSRAM_BSS;
    for (uint32_t i = 0; i < nl && (!title.size || !playpal.size); i += 256) {
        const uint32_t k = nl - i < 256 ? nl - i : 256;
        if (!read_at(&f, dir + i * 16, chunk, k * 16)) goto out;
        for (uint32_t j = 0; j < k; j++) {
            if (!playpal.size && !strncmp(chunk[j].name, "PLAYPAL", 8)) playpal = chunk[j];
            if (!title.size && (!strncmp(chunk[j].name, "TITLEPIC", 8) || !strncmp(chunk[j].name, "TITLE", 8)))
                title = chunk[j];
        }
    }
    if (!title.size || playpal.size < 768 || title.size > LUMP_MAX) goto out;
    static uint8_t pal[256][3] UI_PSRAM_BSS;
    if (!read_at(&f, (uint32_t)playpal.pos, pal, 768)) goto out;
    memset(art->px, 0, TITLE_W * TITLE_H);
    if (title.size == TITLE_W * TITLE_H) {   /* raw: Heretic's and Hexen's TITLE */
        if (!read_at(&f, (uint32_t)title.pos, art->px, TITLE_W * TITLE_H)) goto out;
    } else {
        if (!read_at(&f, (uint32_t)title.pos, lump, (UINT)title.size)) goto out;
        draw_patch(lump, title.size, art->px);
    }
    uint8_t map[256];
    idt_reduce(art->px, TITLE_W * TITLE_H, (const uint8_t (*)[3])pal, maxc, map, art->pal, &art->ncolors);
    for (int i = 0; i < TITLE_W * TITLE_H; i++) art->px[i] = map[art->px[i]];
    art->w = TITLE_W;
    art->h = TITLE_H;
    ok = true;
out:
    f_close(&f);
    return ok;
}
