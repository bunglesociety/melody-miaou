/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Alexis Arakis (Bungle Society) */
/* Melody Miaou 2.1 on the FM-1: the game (the drawing: mm_draw.c). Imagined by Theo, made with his father; its music is
 * Alexis Arakis's album "Evolving still frame", on an 8-bit chip sound (eng_lofi.c, CHIP STEP).
 *
 * The island of melodies, seen from above, screen by screen, in four greens: 36
 * screens in six regions (the islands, the port, the mountain, the gardens, the town at night, the moon), each region
 * ending with its boss (tools/mm_isle.py makes and checks them). The round black cat of Modular Compagnon walks tile by
 * tile (K1 / SELECT across, K2 / ALGO up and down: a notch, a tile).
 *   a bird on a fence     closes an opening in a wall. Near it, it sings: its notes fill its bubble, the keys light
 *                         up; the cat's bubble shows empty rings, the notes to play back, the next key lit. Play them:
 *                         each ring fills; all of them and the bird flies off. A wrong note: it sings again. The
 *                         first bird wants one note, the next two. From the gardens, rings stacked: keys together
 *   the styles            the last bird of a region teaches a chord, a style: GROOVE, ROCK, PUNK, DISCO, TECHNO,
 *                         HIP-HOP. Played anywhere (three keys together), the cat puts on its clothes and dances to its
 *                         groove; by the crossing of a line it opens it (GROOVE the water, ROCK the cliff, PUNK the
 *                         brambles, DISCO the dark fog, TECHNO the ravine). Bumping into a line shows its style
 *   the wrong notes       walk up and down between the walls on the beat; they stop while a bird sings. Touched, the
 *                         cat starts the screen again from its door (the birds gone stay gone)
 *   the bosses            a dance battle as soon as one comes in, to its own music: the boss dances a phrase, the cat
 *                         dances it back (3 phrases at the first, up to 7 at the moon's); a wrong note, all over again
 *                         from the first. Then the region's style finishes it: the whole tune
 * The music: one song a region, on from screen to screen; the bass, then the noise as its birds fly off; the arpeggio
 * and the tune only for the bosses and their defeat. Kept by itself whenever the music changes anyway (a new region, a
 * boss, a boss beaten), and SAVE: the screen, the birds gone, the lines opened, the styles, the bosses.
 *
 *   K1 / SELECT   left / right        K2 / ALGO   up / down (clockwise: up)        K4   the styles learnt, played
 *   keys          the melodies, the styles' chords (the sound: PRESETS)         PLAY   the bird again
 *   SEQ           the book: MES STYLES (K1 chooses, PLAY listens)               SAVE   kept now
 *   HOME held     the title          the title: a knob chooses (CONTINUER / NOUVEAU), a key starts; ENV the options
 *                 (the keys' lights, the music, the melody, the language)       LFO    the sound's numbers
 * The MASTER pot is the volume. */

#include "mm_sprites.h"                         /* (tools/gen_mm.py) */
#include "mm_world.h"                           /* (each level's gates: MM_WORLD[].gm) */
#include "mm_music.h"
#include "mm_isle.h"                            /* (tools/mm_isle.py: the screens, the pictures, the bosses' phrases) */
#include "mm_theme.h"
#define SPLASH_TUNE_MS 3800u
/* 2.8, the end: the cat on the moon, the birds come and sing the theme, then the cast as a film's end (a bar a card) */
#define END_BAR (4u * 60000u / MM_THEME_BPM)
#define END_CAST_MS (4u * END_BAR)                         /* the cast after four bars of the moon */
#define END_NCARD 12u                                      /* the cat, the birds, the enemies, 6 bosses, the idea,
                                                            * the makers (two bars) */
#define END_FIN_MS (END_CAST_MS + END_NCARD * END_BAR)
#include "mm_parts.h"                                      /* (tools/mm_parts.py: the six hidden scores, 2.8) */                               /* (the hero's chords rung: the arpeggios begin) */                           /* (tools/mm_theme.py: the title's theme, by Alexis Arakis) */
#include "m1_pixfont.h"

#define MM_TICK 33u                /* the game's step, ms */
#define IS_T 8                     /* a tile: 8 x 8 cells of the 80 x 80 grid */
#define TR(fr, en) (mm.lang ? (en) : (fr))          /* the game's words: French (0) or English (1), OPTIONS */
/* the styles: their chords (FM-1 keys: 0 F3 .. 7 C4 .. 26 G5), learnt region by region */
enum { SY_NONE, SY_GROOVE, SY_ROCK, SY_PUNK, SY_DISCO, SY_TECHNO, SY_HIPHOP, SY_COUNT };
static const char *const STYLE_NAME[SY_COUNT] = {"", "GROOVE", "ROCK", "PUNK", "DISCO", "TECHNO", "HIP-HOP"};
static const uint32_t STYLE_CHORD[SY_COUNT] = {0, 1u << 7 | 1u << 11 | 1u << 14,     /* C E G */
                                               1u << 7 | 1u << 14 | 1u << 19,        /* C G C */
                                               1u << 14 | 1u << 18 | 1u << 21,       /* G B D */
                                               1u << 4 | 1u << 7 | 1u << 11,         /* A C E */
                                               1u << 9 | 1u << 12 | 1u << 16,        /* D F A */
                                               1u << 12 | 1u << 16 | 1u << 19};
/* 2.5.2: a miaor's chord can come from a studio song (its chords part's first chord): favorites.factory[13][2] 'C',
 * then 2 bytes a style at [4 + 2 s]: the lowest key | 0x80, the two intervals (4 bits each, 0: none) */
#define MMC (favorites.factory[13])
static uint32_t style_chord(uint32_t s)
{
    s %= SY_COUNT;
    if (s && MMC[2] == 'C' && (MMC[4 + 2 * s] & 0x80u)) {
        uint32_t lo = MMC[4 + 2 * s] & 31u, a = MMC[5 + 2 * s] & 15u, b = MMC[5 + 2 * s] >> 4, m = 1u << lo;
        if (a && lo + a < 27u) m |= 1u << (lo + a);
        if (b && lo + b < 27u) m |= 1u << (lo + b);
        return m;
    }
    return STYLE_CHORD[s];
}      /* F A C */
enum { GK_R, GK_F, GK_C, GK_Q, GK_A, GK_O };
static const int8_t DX[4] = {-1, 1, 0, 0}, DY[4] = {0, 0, -1, 1};   /* sides: 0 W 1 E 2 N 3 S */
#define IS_EMAX 4
#define STYLE_T 150u               /* a style's clothes and dance: ticks (5 s) */

/* the states */
enum { ST_TITLE, ST_INTRO, ST_PLAY, ST_DONE, ST_TEACH, ST_LEARNT, ST_BOOK, ST_END, ST_OPT, ST_STUDIO, ST_SPLASH };
enum { MMS_OFF, MMS_WAIT, MMS_SING, MMS_LISTEN, MMS_OPEN, MMS_DANCE };
#define DOOR_TEACH (-2)
#define DOOR_BOOK (-3)
#define DOOR_BOSS (-4)
#define DOOR_FINISH (-5)

/* the screen the cat is on */
static struct {
    uint8_t n;
    const is_room_t *R;
    struct { int8_t x, y, lo, hi, axis, dir; } en[IS_EMAX];
    uint8_t nen;
    uint8_t ex, ey;                /* where he starts again (the tile inside the door he came in by) */
} rm;

static struct {
    uint8_t st, prev;
    uint32_t t0;
    /* the island: what is done (kept) */
    uint8_t known;                 /* styles learnt (0..6) */
    uint8_t beaten;                /* bosses beaten (0..6) */
    uint8_t lockb[8];
    uint8_t obstb[2];
    uint8_t region_seen;
    uint8_t lives, clean, bonus_r;
    uint32_t over_ms, life_ms;
    uint8_t parts, part_new;
    uint16_t end_f;                 /* (the end: what has been started) */        /* 2.8: the hidden scores found (a bit a region), the last one; */
    uint32_t part_ms;               /* when (its stars), the reward said */               /* (no life left: the game starts again, from the very beginning) */  /* 2.7.1, DIFFICILE: the cat's lives; the region so far untouched; its bonus given */
    uint8_t saved, unsaved;
    uint8_t pick;
    /* the cat */
    int8_t cx, cy;
    int8_t mdx, mdy;
    uint8_t prog;
    uint8_t face;
    uint8_t step;
    int8_t qx, qy;
    uint8_t hurt;
    uint8_t bump;
    uint8_t hint, hint_t;          /* bumped into a line: its style, in a bubble */
    uint8_t style, style_t;        /* a style played: its clothes and dance (ticks left) */
    uint8_t bubbles;               /* the bubbles of notes (2.6.1: off; the keys' lights are the help) */
    uint8_t splash_f;
    uint32_t theme_ms;                                     /* (2.6.7: when the title's theme started) */
    uint32_t vs_ms;                /* the boss's VS card shows until (0: none) */
    uint8_t vs_done;
    uint32_t pullup_ms;            /* the rewind: the music comes back then */              /* the switched-on show: its fanfare parts played */
    uint8_t groove_wait;           /* its music waits for the music's next beat (style + 1) */
    uint16_t groove_idx;
    uint32_t groove_ms;
    uint8_t chord_latch;           /* (a chord held: once) */
    uint8_t teach_next;            /* the region's last bird gone: its style next */
    uint32_t restart_ms;           /* the music back on (after the flash written), then */
    /* changing screen */
    uint8_t slide, slide_from, slide_side;
    /* the beat */
    uint32_t beat_ms;
    uint8_t beat;
    uint8_t freeze;
    /* the boss's battle */
    uint8_t battle;                /* on */
    uint8_t ph;                    /* phrases danced back so far */
    uint8_t boss_hit, boss_laugh;  /* (ticks) */
    uint32_t battle_ms;            /* its next phrase, from then */
    /* the melody */
    uint8_t ms;
    int8_t door;
    uint8_t kind;
    uint32_t sing[16], play[8];
    uint8_t nsing, nplay, pos, errs;
    uint32_t held;
    uint8_t sung;
    uint32_t mt;
    uint8_t shake;
    uint8_t anim;
    uint8_t flown, flown_x, flown_y;
    /* the book, K4 */
    uint8_t book_sel;
    uint8_t lis, lis_last;
    uint32_t lis_ms;
    uint8_t flush;
    uint32_t flush_ms, save_ms;
    uint8_t diag;
    uint8_t bravo_t;
    /* the options */
    uint8_t opt_lights, opt_music, opt_mel, opt_sel;   /* opt_lights: the difficulty, 0 FACILE 1 NORMAL 2 DIFFICILE */
    uint8_t lang;
    uint8_t pad;
    const char *tag;
    uint32_t tag_ms;
    uint16_t dance;
    uint32_t active_ms;
    uint8_t home_down;
    uint32_t home_ms;
    uint32_t tick_ms;
    uint32_t tick;
    uint8_t dirty;
    uint8_t test_safe;             /* (the host's robot: the enemies harmless) */
    /* the boss's minions: after each phrase played back, the cat dodges them (2.8.3) */
    uint32_t dodge_ms;             /* the dodge ends (0: none) */
    uint32_t dodge_t0;             /* .. began (harmless for a moment) */
    uint32_t dodge_last;           /* their last move */
    uint8_t dodged;                /* this phrase: done */
    uint8_t boss_help;             /* FACILE, a boss phrase missed: note by note (2.8.4) */
    uint8_t nmin;
    int16_t minx[6], miny[6], minvx[6], minvy[6];   /* px x16, px/s x16 */
    uint16_t dodges, dodge_hits;   /* (counted, for the robot) */
    /* the studio */
    uint8_t st_trk, st_step;       /* the cursor: track (0 the melody .. 3 the drums), step */
    uint8_t st_style;              /* the style its accompaniment came from (1..6) */
    uint8_t st_slot;               /* the song (0..3: Felucca's four projects) */
    uint8_t st_rec;                /* the keys: STM_JAM they only sound, STM_STEP at the cursor, STM_REC as it plays */
    uint8_t st_end;                /* STEP: the note held, its last step (K1 turned while it is held: longer) */
    uint8_t st_rec_last;           /* REC: the step the held note reached */
    uint32_t st_rec_keys;          /* REC: the keys of the note being held */
    uint32_t st_clear_ms;          /* SCL pressed once: again within 1.5 s clears the track */
    uint8_t st_put_save;
    uint32_t erase_ms;             /* TOUT EFFACER: a key held since (0: none) */
    uint8_t erase_go;              /* .. done: everything erased once the music has stopped */
    uint8_t st_snd[4];
    uint8_t glo_state, glo_pick;   /* GLO: the window open (OCT choose the region, SAVE: yes, else: no) */
    uint32_t glo_ms;             /* each part's sound (eng_lofi.c 5 + this) */           /* SAVE: written once the music has stopped */
} mm = {.door = -1};

#define M1T (&trk[0])
#define MM_NSND 3u
#define ENGI_LOFI 3u
static const uint8_t MM_SND[MM_NSND][2] = {{ENGI_LOFI, 5}, {ENGI_LOFI, 6}, {ENGI_LOFI, 7}};
static const char *const MM_SND_FR[MM_NSND] = {"CARRE", "FIN", "FLUTE"};
static const char *const MM_SND_EN[MM_NSND] = {"SQUARE", "THIN", "FLUTE"};
#define MM_SND_NAME (mm.lang ? MM_SND_EN : MM_SND_FR)
#define MMG (favorites.factory[13] + 24)
enum { MMG_MAGIC, MMG_LEVLO, MMG_LEVHI, MMG_PAD, MMG_SNDV, MMG_LIGHTS, MMG_MUSIC, MMG_OPTV };
/* the game: favorites.factory[14], a row no engine has here. [0] 'J' (2.1), [1] the screen, [2] the styles learnt,
 * [3] the bosses beaten, [4..11] the birds gone, [12..13] the lines opened, [30] the language (0xB0 + it), [31] the
 * MELODIE option (0xA0 + it) */
#define MMS (favorites.factory[14])

static uint32_t lowkey(uint32_t m)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if ((m >> k) & 1u)
            return k;
    return 0;
}
/* 2.7: each region its key (semitones from C): the islands C, the port G, the mountain D, the gardens A, the night E,
 * the moon F#. The birds, the bosses, the miaors' chords, the gimmicks and the music go up or down together; a
 * phrase moves by an octave more when it would leave the keyboard (0 F3 .. 26 G5). A region on a studio song: C. */
static const int8_t KEY_OFF[6] = {0, -5, 2, -3, 4, 6};
static uint8_t mel_fixed;                                  /* (2.7.5: a miaor's chord: the same in every region) */
static int8_t rgn_key;
static int32_t rgn_key_of(void);
#define KEYS_ALL 0x07FFFFFFu
static uint32_t tx_by(uint32_t m, int32_t s) { return (s >= 0 ? m << s : m >> -s) & KEYS_ALL; }
static int32_t tx_shift(uint32_t u)                        /* the region's shift for keys u, an octave off if it must */
{
    int32_t k = rgn_key_of(), c[3], i;
    c[0] = k; c[1] = k > 0 ? k - 12 : k + 12; c[2] = k > 0 ? k + 12 : k - 12;
    for (i = 0; i < 3; i++)
        if (tx_by(tx_by(u, c[i]), -c[i]) == (u & KEYS_ALL))
            return c[i];
    return 0;
}
static uint32_t tx(uint32_t m) { return tx_by(m, tx_shift(m)); }
static uint32_t bits(uint32_t m)
{
    uint32_t n = 0;
    for (; m; m &= m - 1u)
        n++;
    return n;
}

/* ------------------------------------------------------------ the sound */
static void mm_world(void)
{
    track_t *t = M1T;
    t->p[P_DLY] = 0;
    t->p[P_LD_FLT] = 0;
    t->p[P_LD_PIT] = 0;
    t->p[P_LD_AMP] = 0;
    t->p[P_LWAVE] = 0;
    t->p[P_REV] = 0;
    m1_vtape = 0;
    m1_vwarm = 0;
    m1_vintage = 0;
}
static void mm_sound(uint32_t s)
{
    track_t *t = M1T;
    mm.pad = (uint8_t)(s % MM_NSND);
    fm1_irq_off();
    t->eng_req = MM_SND[mm.pad][0];
    fm1_irq_on();
    apply_preset_to(t, MM_SND[mm.pad][1]);
    {   /* the melody: 16 dB under the default level (from it: a change of sound keeps its level), the option +- */
        static const int16_t MEL_DB[5] = {-120, -60, 0, 60, 120};
        int32_t want = LEVEL_DB_X10[clamp(TP[P_LEVEL].def, 0, 127)] - 160 + MEL_DB[mm.opt_mel % 5u], i, best = 1;
        for (i = 1; i < 128; i++)
            if (LEVEL_DB_X10[i] <= want)
                best = i;
        t->p[P_LEVEL] = (int16_t)best;
    }
    t->p[P_AMODE] = 0;
    t->p[P_CHRD] = CH_OFF;
    t->p[P_QUANT] = QN_OFF;
    mm_world();
}

/* the bird's voice: steps of keys played as if pressed (seq.c keyboard_block reads mm_vkeys), their LEDs lit */
static struct {
    uint8_t n, i, phase, busy;
    uint32_t key[16];
    uint32_t ledmask;
    uint16_t on, gap;
    uint32_t t;
    uint32_t lit;
} mv;
static void mv_start(const uint32_t *k, uint32_t n, uint32_t on, uint32_t gap, uint32_t ledmask)
{
    uint32_t i;
    if (n > 16u)
        n = 16u;
    for (i = 0; i < n; i++)
        mv.key[i] = k[i];
    mv.n = (uint8_t)n;
    mv.i = 0;
    mv.phase = 0;
    mv.on = (uint16_t)on;
    mv.gap = (uint16_t)gap;
    mv.ledmask = ledmask;
    mv.busy = 1;
    mv.t = fm1_ms;
}
static void mv_keys(const uint8_t *k, uint32_t n, uint32_t on, uint32_t gap)
{
    uint32_t s[16], i, u = 0;
    int32_t sh;
    for (i = 0; i < n && i < 16u; i++)
        u |= 1u << k[i];
    sh = tx_shift(u);                                      /* (in the region's key) */
    for (i = 0; i < n && i < 16u; i++)
        s[i] = tx_by(1u << k[i], sh);
    mv_start(s, n, on, gap, 0xFFFFu);
}
static void mv_stop(void)
{
    mv.busy = 0;
    mv.lit = 0;
    mm_vkeys = 0;
}
static void mv_tick(void)
{
    uint32_t now = fm1_ms;
    if (!mv.busy || (int32_t)(now - mv.t) < 0)
        return;
    if (mv.phase == 0) {
        mm_vkeys = mv.key[mv.i];
        mv.lit = ((mv.ledmask >> mv.i) & 1u) ? mv.key[mv.i] : 0u;
        mv.t = now + (mv.key[mv.i] ? mv.on : mv.on / 2u);
        mv.phase = 1;
    } else {
        mm_vkeys = 0;
        mv.lit = 0;
        mv.t = now + mv.gap;
        mv.phase = 0;
        if (++mv.i >= mv.n)
            mv.busy = 0;
    }
}
static const uint8_t JINGLE[4] = {7, 11, 14, 19};
static void mm_jingle(void) { mv_keys(JINGLE, 4, 90, 20); }
static const uint8_t OUCH[2] = {11, 7};                                     /* touched: two soft notes down, in the key */
static void mm_ouch(void) { mv_keys(OUCH, 2, 110, 30); }
/* 2.4, the sound system's gimmicks: the dub siren (a bird opens), the air horn (a boss down), the rewind */
static const uint8_t SIREN[8] = {19, 23, 19, 23, 19, 23, 19, 26};
static void mm_siren(void) { mv_keys(SIREN, 8, 55, 5); }
static const uint32_t HORN[5] = {1u << 19 | 1u << 23 | 1u << 26, 1u << 19 | 1u << 23 | 1u << 26, 0,
                                  1u << 19 | 1u << 23 | 1u << 26, 1u << 14 | 1u << 19 | 1u << 23 | 1u << 26};
static void mm_horn(void)                                  /* (2.6: a chord, pa pa .. paaa; 2.7: in the key) */
{
    uint32_t h[5], i;
    int32_t sh = tx_shift(HORN[4]);
    for (i = 0; i < 5u; i++)
        h[i] = tx_by(HORN[i], sh);
    mv_start(h, 5, 90, 30, 0xFFFFu);
}
static const uint8_t PULLUP[10] = {26, 24, 23, 21, 19, 16, 14, 11, 7, 2};
static void mm_pullup(void)                                /* the music stops, winds down, and comes back from the top */
{
    mv_keys(PULLUP, 10, 34, 6);
    transport_req = 2;
    mm.pullup_ms = (fm1_ms + 1100u) | 1u;
}
/* each style's groove, on the keys' sound: a few bars of it (steps: keys together, 0 a rest) */
static void style_groove(uint32_t s)
{
    uint32_t c = style_chord(s), lo = lowkey(c), g[16], i, n = 0, on = 120, gap = 30;
    switch (s) {
    case SY_GROOVE:                                                          /* the chord on the off-beats */
        for (i = 0; i < 8u; i++) g[n++] = (i & 1u) ? c : (i == 0u || i == 4u ? 1u << lo : 0u);
        on = 150; gap = 40; break;
    case SY_ROCK:                                                            /* chugs, then the chord rings */
        for (i = 0; i < 7u; i++) g[n++] = 1u << lo | 1u << (lo + 7u);
        g[n++] = c; on = 90; gap = 25; break;
    case SY_PUNK:                                                            /* fast, down-strokes */
        for (i = 0; i < 12u; i++) g[n++] = (i & 3u) == 3u ? c : 1u << lo | 1u << (lo + 7u);
        on = 60; gap = 15; break;
    case SY_DISCO:                                                           /* the octave bass bounce */
        for (i = 0; i < 8u; i++) g[n++] = (i & 1u) ? 1u << (lo + 12u > 26u ? lo : lo + 12u) : 1u << lo;
        g[n++] = c; on = 110; gap = 25; break;
    case SY_TECHNO:                                                          /* the chord's notes, round and round */
        for (i = 0; i < 12u; i++) {
            uint32_t m = c, k = i % 3u;
            while (k--) m &= m - 1u;
            g[n++] = 1u << lowkey(m);
        }
        on = 55; gap = 15; break;
    default:                                                                 /* HIP-HOP: boom bap */
        g[n++] = 1u << lo; g[n++] = 0; g[n++] = 0; g[n++] = 1u << lo;
        g[n++] = c; g[n++] = 0; g[n++] = 1u << lo; g[n++] = c;
        on = 150; gap = 50; break;
    }
    if (song.playing && song.g[G_BPM] >= 40) {                               /* on the music's tempo: 8ths or 16ths */
        uint32_t u = (s == SY_PUNK || s == SY_TECHNO) ? 1u : 2u, st16 = 15000u / (uint32_t)song.g[G_BPM];
        on = u * st16 * 3u / 4u;
        gap = u * st16 - on;
    }
    mv_start(g, n, on, gap, 0xFFFFu);
}

/* ------------------------------------------------------------ the music (mm_music.h) */
static struct { uint8_t song, layers, tune, full; uint8_t custom, role[3], clv[3]; } mu = {0xFF, 0, 0, 0, 0, {1, 2, 3}, {0}};
static int32_t rgn_key_of(void) { return mu.custom ? 0 : rgn_key; }   /* (a studio song keeps its own key: C) */
/* 2.5: a region can play a song of the studio: MMS[20..22], 3 bits a region (0 none, 1..4 the song) */
static step_t cust_mel[NSTEP];                             /* its melody: the tune, when the region is done */
static uint8_t cust_len;
static uint32_t studio_region(uint32_t r)
{
    uint32_t bits = MMS[20] | (uint32_t)MMS[21] << 8 | (uint32_t)MMS[22] << 16;
    return r < 6u ? (bits >> (r * 3u)) & 7u : 0u;
}
static uint32_t studio_boss(uint32_t r)                   /* a boss's own studio song: MMS[23..25] */
{
    uint32_t bits = MMS[23] | (uint32_t)MMS[24] << 8 | (uint32_t)MMS[25] << 16;
    return r < 6u ? (bits >> (r * 3u)) & 7u : 0u;
}
static void studio_boss_set(uint32_t r, uint32_t v)
{
    uint32_t bits = MMS[23] | (uint32_t)MMS[24] << 8 | (uint32_t)MMS[25] << 16;
    if (r >= 6u) return;
    bits = (bits & ~(7u << (r * 3u))) | (v & 7u) << (r * 3u);
    MMS[23] = (uint8_t)bits; MMS[24] = (uint8_t)(bits >> 8); MMS[25] = (uint8_t)(bits >> 16);
}
static void studio_region_set(uint32_t r, uint32_t v)
{
    uint32_t bits = MMS[20] | (uint32_t)MMS[21] << 8 | (uint32_t)MMS[22] << 16;
    if (r >= 6u) return;
    bits = (bits & ~(7u << (r * 3u))) | (v & 7u) << (r * 3u);
    MMS[20] = (uint8_t)bits; MMS[21] = (uint8_t)(bits >> 8); MMS[22] = (uint8_t)(bits >> 16);
}
static void mu_fill(track_t *t, const mm_ev_t *ev, uint32_t nev, uint32_t nstep, uint32_t div)
{
    uint32_t i, k;
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &t->step[i];
        s->n = 0;
        s->time = ST_REST;
        s->flags = 0;
        s->vel = 0;
        s->hit = s->acc = 0;
        s->probability = 0;
    }
    for (i = 0; i < nev; i++) {
        const mm_ev_t *e = &ev[i];
        step_t *s = &t->step[e->step % NSTEP];
        s->time = ST_NOTE;
        s->n = e->n;
        s->vel = e->vel;
        for (k = 0; k < 4u; k++)
            s->note[k] = e->note[k];
        for (k = 1; k < e->len && e->step + k < nstep && e->step + k < NSTEP; k++)
            t->step[e->step + k].time = ST_TIE;
    }
    t->p[P_SLEN] = (int16_t)(nstep ? nstep : 1u);
    t->p[P_SDIV] = (int16_t)div;
    t->p[P_SGATE] = 120;
    t->p[P_SSWING] = 0;
}
/* the bass, then the noise; the arpeggio (the tune's own line) only with a boss or the tune */
static void mu_layers(uint32_t n)
{
    const mm_song_t *S = &MM_SONG[mu.song % MM_NWORLD];
    uint32_t i;
    mu.layers = (uint8_t)(n > 3u ? 3u : n);
    for (i = 0; i < 3u; i++) {
        static const int8_t ADD[5] = {0, -14, 0, 10, 20};
        int32_t lv = (mu.custom ? mu.clv[i] : S->part[i].level) + ADD[mm.opt_music % 5u];
        track_t *tk = &trk[mu.custom ? mu.role[i] : i + 1u];
        int on = mm.opt_music != 0u && (i == 1u ? (mu.tune || mu.full || (mu.custom ? mu.layers >= 1u : mu.layers >= 2u))
                                                      && !mm.style_t                  /* (2.7.4: no drums in the game's */
                                                : i == 0u ? mu.layers >= 1u && (mu.custom || !mm.style_t)    /* own music: */
                                                          : mu.custom && mu.layers >= 2u);
                                                                                     /* the chords come with the birds) */
        if (lv > 127) lv = 127;
        tk->p[P_LEVEL] = (int16_t)(on ? (lv < 1 ? 1 : lv) : 0);
        tk->p[P_MUTE] = (int16_t)!on;
    }
}
static void mu_load(uint32_t level)
{
    const mm_song_t *S = &MM_SONG[(level - 1u) % MM_NWORLD];
    uint32_t i;
    if (mu.song == (level - 1u) % MM_NWORLD) {
        if (!song.playing && transport_req != 1u)
            transport_req = 1;
        return;
    }
    mu.song = (uint8_t)((level - 1u) % MM_NWORLD);
    mu.custom = 0;
    transport_req = 2;
    for (i = 0; i < 3u; i++) {
        track_t *t = &trk[i + 1u];
        const mm_part_t *p = &S->part[i];
        fm1_irq_off();
        t->eng_req = p->eng;
        fm1_irq_on();
        apply_preset_to(t, p->preset);
        t->p[P_AMODE] = 0;
        t->p[P_CHRD] = CH_OFF;
        t->p[P_QUANT] = QN_OFF;
        t->p[P_TRANS] = rgn_key;                           /* (2.7: in the region's key) */
        t->p[P_DLY] = (int16_t)(i == 1u && mu.song >= 24u ? 46 : 0);          /* (2.4: the dub's echo, the night, the moon) */
        t->p[P_REV] = 0;
        mu_fill(t, p->ev, p->nev, p->nstep, 2);
    }
    mu_fill(&trk[0], 0, 0, 16, 1);
    mu.tune = 0;
    song.g[G_BPM] = S->bpm;
    song.g[G_SWING] = 0;
    mu_layers(1);
    transport_req = 1;
}
static void mu_tune(int on)
{
    const mm_song_t *S = &MM_SONG[mu.song % MM_NWORLD];
    mu.tune = (uint8_t)on;
    if (mu.custom) {                                       /* a studio song: its own melody is the tune */
        uint32_t i;
        if (on) {
            mu_layers(3);
            for (i = 0; i < NSTEP; i++) trk[0].step[i] = cust_mel[i];
            trk[0].p[P_SLEN] = cust_len;
            trk[0].p[P_SDIV] = 2;
            transport_req = 3;
        } else {
            mu_fill(&trk[0], 0, 0, 16, 1);
            mu_layers(mu.layers);
        }
        return;
    }
    if (on) {
        mu_layers(3);
        mu_fill(&trk[0], S->tune, S->ntune, S->tlen, S->tdiv);
        trk[0].p[P_TRANS] = rgn_key;                       /* (the tune in the key; the keys' own notes at 0 after) */
        transport_req = 3;
    } else {
        trk[0].p[P_TRANS] = 0;
        mu_fill(&trk[0], 0, 0, 16, 1);
        mu_layers(mu.layers);
    }
}
static uint32_t mu_tune_ms(void)
{
    const mm_song_t *S = &MM_SONG[mu.song % MM_NWORLD];
    if (mu.custom)
        return (uint32_t)cust_len * 15000u / (uint32_t)(song.g[G_BPM] > 20 ? song.g[G_BPM] : 100);
    return (uint32_t)S->tlen * (S->tdiv ? 30000u : 60000u) / S->bpm;
}
static uint32_t mu_beat_len(void)
{
    const mm_song_t *S = &MM_SONG[mu.song % MM_NWORLD];
    if (mu.custom)
        return 60000u / (uint32_t)(song.g[G_BPM] > 20 ? song.g[G_BPM] : 100);
    return 60000u / (S->bpm ? S->bpm : 80u);
}

/* ------------------------------------------------------------ the island */
static uint32_t lock_base(uint32_t n)
{
    uint32_t i, b = 0;
    for (i = 0; i < n; i++)
        b += IS_ROOM[i].nlock;
    return b;
}
static uint32_t obst_base(uint32_t n)
{
    uint32_t i, b = 0;
    for (i = 0; i < n; i++)
        b += IS_ROOM[i].obst != 0u;
    return b;
}
static int lock_open(uint32_t n, uint32_t i)
{
    uint32_t b = lock_base(n) + i;
    return (mm.lockb[b >> 3] >> (b & 7u)) & 1u;
}
static int obst_open(uint32_t n)
{
    uint32_t b = obst_base(n);
    return IS_ROOM[n].obst ? (mm.obstb[b >> 3] >> (b & 7u)) & 1u : 1;
}
static uint32_t locks_open(uint32_t n)
{
    uint32_t i, k = 0;
    for (i = 0; i < IS_ROOM[n].nlock; i++)
        k += (uint32_t)lock_open(n, i);
    return k;
}
static uint32_t region_birds_open(uint32_t r)
{
    uint32_t n, k = 0;
    for (n = 0; n < IS_NROOM; n++)
        if (IS_ROOM[n].region == r)
            k += locks_open(n);
    return k;
}
static int boss_beaten(uint32_t n) { return IS_ROOM[n].boss && mm.beaten > IS_ROOM[n].region; }
static uint32_t mm_known(uint32_t s) { return s >= 1u && s < SY_COUNT && mm.known >= s; }
static uint32_t mm_nstyle(void) { return mm.known < SY_COUNT - 1u ? mm.known : SY_COUNT - 1u; }
/* a region's song: its first screen's level; a boss: its region's last */
static uint32_t room_song(uint32_t n) { return IS_ROOM[n].level; }
static uint32_t region_song(uint32_t r)
{
    uint32_t n;
    for (n = 0; n < IS_NROOM; n++)
        if (IS_ROOM[n].region == r)
            return IS_ROOM[n].level;
    return 1;
}
static uint32_t song_of(uint32_t n) { return IS_ROOM[n].boss ? room_song(n) : region_song(IS_ROOM[n].region); }
static void mm_sound(uint32_t i);
static void mu_custom(uint32_t slot)                       /* a studio song as the region's music */
{
    uint32_t i;
    if (mu.custom && mu.song == (0x80u | slot)) {
        if (!song.playing && transport_req != 1u)
            transport_req = 1;
        return;
    }
    transport_req = 2;
    project_load(slot);
    for (i = 0; i < NSTEP; i++) {                                            /* (its melody kept for the tune) */
        cust_mel[i] = trk[0].step[i];
        trk[0].step[i].time = ST_REST;
        trk[0].step[i].n = 0;
    }
    cust_len = (uint8_t)(trk[0].p[P_SLEN] > 0 && trk[0].p[P_SLEN] <= 64 ? trk[0].p[P_SLEN] : 16);
    song.sel = 0;                                                            /* (the song keeps the studio's cursor: */
    trk[0].p[P_MUTE] = 0;                                                    /*  the keys and the birds on the melody) */
    mm_sound(mm.pad);
    mu.custom = 1;
    mu.song = (uint8_t)(0x80u | slot);
    mu.role[0] = 2; mu.role[1] = 1; mu.role[2] = 3;                          /* bass, chords, drums */
    for (i = 0; i < 3u; i++)
        mu.clv[i] = (uint8_t)clamp(trk[mu.role[i]].p[P_LEVEL], 1, 127);
    transport_req = 1;
}
#ifndef MM_HOST_PROJ
static int project_notes(uint32_t slot)                    /* a saved project with at least one note (project.c) */
{
    uint32_t k, i;
    if (!project_used(slot))                               /* (decodes it into proj_scratch) */
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NSTEP; i++)
            if (proj_scratch.t[k].step[i].time == ST_NOTE)
                return 1;
    return 0;
}
#endif
/* a studio song for the game: saved, and not emptied (an emptied one: the region's or the boss's own music back) */
static int studio_song_ok(uint32_t slot) { return project_notes(slot); }
static void room_music(void)
{
    uint32_t cs = studio_region(rm.R->region);
    if (rm.R->boss && !boss_beaten(rm.n) && studio_boss(rm.R->region))        /* (a boss: its own, if it has one) */
        cs = studio_boss(rm.R->region);
    mu.full = (uint8_t)(rm.R->boss && !boss_beaten(rm.n));
    if (cs && studio_song_ok(cs - 1u))
        mu_custom(cs - 1u);
    else
        mu_load(song_of(rm.n));
    mu_layers(rm.R->boss ? 2u : 1u + (region_birds_open(rm.R->region) ? 1u : 0u));
}

static uint32_t tile_at(int32_t x, int32_t y)
{
    if (x < 0 || y < 0 || x >= 10 || y >= 10)
        return TI_WALL;
    return rm.R->t[y * 10 + x];
}
static int32_t lock_index(int32_t x, int32_t y)
{
    uint32_t i;
    for (i = 0; i < rm.R->nlock; i++)
        if (rm.R->lock[3u * i] == x && rm.R->lock[3u * i + 1u] == y)
            return (int32_t)i;
    return -1;
}
static int passable(int32_t x, int32_t y)
{
    switch (tile_at(x, y)) {
    case TI_FLOOR: case TI_FLOWER: case TI_DOOR: return 1;
    case TI_LOCK: { int32_t i = lock_index(x, y); return i >= 0 && lock_open(rm.n, (uint32_t)i); }
    case TI_OBST: return x == rm.R->ox && y == rm.R->oy && obst_open(rm.n);
    case TI_BGATE: return boss_beaten(rm.n);
    default: return 0;
    }
}
static int en_floor(int32_t x, int32_t y)
{
    uint32_t t = tile_at(x, y);
    return t == TI_FLOOR || t == TI_FLOWER;
}
static void mel_end(void);
static void room_enter(uint32_t n, int32_t side)                             /* side: the door he came in by, -1 start */
{
    uint32_t i;
    rm.n = (uint8_t)n;
    rm.R = &IS_ROOM[n];
    rgn_key = KEY_OFF[rm.R->region % 6u];                  /* (2.7: the region's key) */
    rm.nen = (uint8_t)(rm.R->nen > IS_EMAX ? IS_EMAX : rm.R->nen);
    for (i = 0; i < rm.nen; i++) {
        const uint8_t *e = rm.R->en + 5u * i;
        rm.en[i].x = (int8_t)e[0];
        rm.en[i].y = (int8_t)e[1];
        rm.en[i].lo = (int8_t)e[2];
        rm.en[i].hi = (int8_t)e[3];
        rm.en[i].axis = (int8_t)e[4];
        rm.en[i].dir = 1;
    }
    if (side < 0) {
        if (rm.R->side_in == 255u) {
            rm.ex = rm.R->sx;
            rm.ey = rm.R->sy;
        } else {
            side = rm.R->side_in;
        }
    }
    if (side >= 0) {
        int32_t d = rm.R->side_in == side ? rm.R->door_in : rm.R->door_out, x, y;
        x = side == 0 ? 0 : side == 1 ? 9 : d;
        y = side == 2 ? 0 : side == 3 ? 9 : d;
        rm.ex = (uint8_t)(x - DX[side]);
        rm.ey = (uint8_t)(y - DY[side]);
    }
    mm.cx = (int8_t)rm.ex;
    mm.cy = (int8_t)rm.ey;
    mm.prog = 0;
    mm.mdx = mm.mdy = 0;
    mm.qx = mm.qy = 0;
    mm.freeze = 1;
    mm.battle = (uint8_t)(rm.R->boss && !boss_beaten(n));
    if (mm.battle && mm.opt_lights >= 2u && mm.clean && mm.bonus_r != rm.R->region + 1u) {
        mm.bonus_r = (uint8_t)(rm.R->region + 1u);           /* (DIFFICILE: the region untouched, a life more) */
        if (mm.lives < 9u)
            mm.lives++;
        mm.life_ms = fm1_ms | 1u;
    }
    mm.dodge_ms = 0;
    mm.nmin = 0;
    mm.dodged = 1;                                         /* (2.8.3: no dodge owed before the first phrase) */
    mm.boss_help = 0;
    mm.ph = 0;
    mm.vs_done = 0;
    mm.vs_ms = 0;
    mm.battle_ms = fm1_ms + 1500u;
    if (!mm.slide)
        room_music();
    mm.beat_ms = fm1_ms + mu_beat_len();
}

/* ------------------------------------------------------------ kept */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "MM"
#endif
/* the firmware's mark in the save (MMS[29]): another one installed, the game starts again */
static uint8_t mm_stamp(void)
{
    const char *v = FELUCCA_VERSION;
    uint32_t h = 2166136261u;
    while (*v)
        h = (h ^ (uint8_t)*v++) * 16777619u;
    h = (h ^ (h >> 8) ^ (h >> 16) ^ (h >> 24)) & 255u;
    return (uint8_t)(h == 0u || h == 255u ? 1u : h);
}
static void game_write(void)
{
    uint32_t i;
    MMS[0] = 'J';
    MMS[1] = rm.n;
    MMS[2] = mm.known;
    MMS[3] = mm.beaten;
    for (i = 0; i < 8u; i++)
        MMS[4u + i] = mm.lockb[i];
    MMS[12] = mm.obstb[0];
    MMS[13] = mm.obstb[1];
    MMS[14] = (uint8_t)(0xD0u | (mm.lives & 15u));         /* (2.7.1: the lives, DIFFICILE) */
    MMS[15] = (uint8_t)(0xE0u | (mm.clean & 1u) | (mm.bonus_r & 7u) << 1);
    mm.saved = 1;
    mm.unsaved = 0;
}
static void game_read(void)
{
    uint32_t i;
    mm.known = (uint8_t)(MMS[2] < SY_COUNT ? MMS[2] : 0u);
    mm.beaten = (uint8_t)(MMS[3] <= 6u ? MMS[3] : 0u);
    for (i = 0; i < 8u; i++)
        mm.lockb[i] = MMS[4u + i];
    mm.obstb[0] = MMS[12];
    mm.obstb[1] = MMS[13];
    mm.lives = (uint8_t)((MMS[14] & 0xF0u) == 0xD0u && (MMS[14] & 15u) ? MMS[14] & 15u : 3u);
    mm.clean = (uint8_t)((MMS[15] & 0xF0u) == 0xE0u ? MMS[15] & 1u : 1u);
    mm.bonus_r = (uint8_t)((MMS[15] & 0xF0u) == 0xE0u ? (MMS[15] >> 1) & 7u : 0u);
}
static void game_reset(void)
{
    uint32_t i;
    mm.known = mm.beaten = 0;
    for (i = 0; i < 8u; i++)
        mm.lockb[i] = 0;
    mm.obstb[0] = mm.obstb[1] = 0;
    mm.lives = 3;
    mm.clean = 1;
    mm.bonus_r = 0;
}
static void mm_save(void)
{
    MMG[MMG_MAGIC] = 'Z';
    MMG[MMG_SNDV] = 3;
    MMG[MMG_PAD] = mm.pad;
    MMG[MMG_LIGHTS] = mm.opt_lights;
    MMG[MMG_MUSIC] = mm.opt_music;
    MMG[MMG_OPTV] = 2;
    MMS[31] = (uint8_t)(0xA0u | mm.opt_mel);
    MMS[30] = (uint8_t)(0xB0u | mm.lang);
    MMS[26] = (uint8_t)(0xC0u | (mm.st_slot & 3u));                         /* (the studio's song, kept: 2.6.5) */
    MMS[16] = (uint8_t)(0x80u | (mm.parts & 0x3Fu));                         /* (the scores found: kept, 2.8) */
    mm.save_ms = fm1_ms;
    settings_save();
}
static void game_save_now(void)                                              /* SAVE: now (the music stops a moment) */
{
    game_write();
    mm_save();
}
/* the music changes anyway: the flash is written while it is stopped (project.c settings_poll) */
static void game_save_quiet(void)
{
    game_write();
    mm_save();
    mm.save_ms = 0;
    transport_req = 2;
}

/* ------------------------------------------------------------ the melodies */
/* the difficulty (2.7.1): the keys light as the bird sings, in every mode. FACILE: after a wrong note, the keys to
 * play light one by one and wait. NORMAL: the bird sings it again, as fast. DIFFICILE: as NORMAL, with three lives. */
static uint32_t sing_lights(void) { return 0xFFFFu; }
static void mel_begin(int32_t door, uint32_t kind, const uint32_t *sing, uint32_t ns, const uint32_t *play, uint32_t np)
{
    uint32_t i, u = 0;
    int32_t sh;
    mm.lis = 0;
    mm.door = (int8_t)door;
    mm.kind = (uint8_t)kind;
    mm.nsing = (uint8_t)(ns > 16u ? 16u : ns);
    mm.nplay = (uint8_t)(np > 8u ? 8u : np);
    for (i = 0; i < mm.nsing; i++)
        u |= sing[i];
    for (i = 0; i < mm.nplay; i++)
        u |= play[i];
    sh = mel_fixed ? 0 : tx_shift(u);                      /* 2.7: the whole phrase in the region's key (not a miaor) */
    for (i = 0; i < mm.nsing; i++)
        mm.sing[i] = tx_by(sing[i], sh);
    for (i = 0; i < mm.nplay; i++)
        mm.play[i] = tx_by(play[i], sh);
    mm.errs = 0;
    mm.pos = 0;
    mm.held = 0;
    mm.sung = 0;
    mm.ms = MMS_WAIT;
    mm.mt = fm1_ms;
}
static void mel_chord(int32_t door, uint32_t c) { mel_fixed = 1; mel_begin(door, GK_A, &c, 1, &c, 1); mel_fixed = 0; }
static void mel_end(void)
{
    mm.ms = MMS_OFF;
    mm.door = -1;
    mv_stop();
}
static void battle_miss(void);
static void dodge_start(void);
static void mel_keys(uint32_t keys)
{
    while (keys) {
        uint32_t want, k = lowkey(keys), m;
        if (mm.ms == MMS_SING) {
            if (mm.door == DOOR_BOSS)                                         /* (the boss: let it dance its phrase) */
                return;
            mv_stop();
            mm.ms = MMS_LISTEN;
            mm.pos = 0;
            mm.held = 0;
        }
        if (mm.ms != MMS_LISTEN)
            return;
        want = mm.play[mm.pos];
        m = bits(want) > 1u ? keys : 1u << k;
        keys &= ~m;
        if (!(m & ~want)) {
            mm.held |= m;
            if ((mm.held & want) != want)
                continue;
            mm.held = 0;
            if (mm.door == DOOR_BOSS)
                mm.dance = 1;                                                /* (a step of the dance) */
            if (++mm.pos >= mm.nplay) {
                mm.ms = MMS_OPEN;
                mm.anim = 0;
                mm.mt = fm1_ms;
                return;
            }
            continue;
        }
        mm.errs++;
        mm.pos = 0;
        mm.held = 0;
        mm.shake = 10;
        mm.ms = MMS_WAIT;
        mm.mt = fm1_ms + 500u;
        if (mm.door == DOOR_BOSS)
            battle_miss();
        return;
    }
}
static uint32_t mel_help(void)                                               /* the key to play next, lit */
{
    if (mm.ms != MMS_LISTEN || mm.opt_lights != 0u || !mm.errs)           /* (FACILE, once missed: note by note) */
        return 0;
    return mm.play[mm.pos];
}
static void lock_opened(uint32_t i);
static void battle_phrase_won(void);
static void style_cast(uint32_t s);
static void mm_go(uint32_t st);
static const char *part_reward(uint32_t r);
static void mel_tick(void)
{
    uint32_t now = fm1_ms;
    if (mm.shake)
        mm.shake--;
    switch (mm.ms) {
    case MMS_WAIT:
        if ((int32_t)(now - mm.mt) >= 450) {
            uint32_t slow = mm.opt_lights == 0u && mm.errs >= 3u;           /* (FACILE: slower at the third miss) */
            mv_start(mm.sing, mm.nsing, slow ? 480u : 330u, slow ? 160u : 90u, sing_lights());
            mm.ms = MMS_SING;
            mm.sung = 0;
        }
        break;
    case MMS_SING:
        mm.sung = (uint8_t)(mv.i + (mv.phase == 1u));
        if (!mv.busy) {                                                      /* (2.8.3: the boss too, answered at once) */
            mm.ms = MMS_LISTEN;
            mm.pos = 0;
            mm.held = 0;
        }
        break;
    case MMS_OPEN:
        if (++mm.anim >= 9u) {
            int32_t d = mm.door;
            if (d >= 0) {
                mm.ms = MMS_DANCE;
                mm.anim = 0;
                mm.dance = 1;
                mm_jingle();
                lock_opened((uint32_t)d);
            } else if (d == DOOR_BOSS) {
                mm.ms = MMS_OFF;
                mm.door = -1;
                battle_phrase_won();
            } else if (d == DOOR_FINISH) {                                   /* the style finishes the boss */
                mm.ms = MMS_OFF;
                mm.door = -1;
                style_cast(rm.R->region + 1u);
                mm.boss_hit = 60;
                mm.beaten = (uint8_t)(rm.R->region + 1u);
                mm.battle = 0;
                mm.qx = mm.qy = 0;
                mu.full = 0;
                mu_tune(1);
                if (rm.R->boss)
                    mm_horn();
                mm_go(ST_DONE);
            } else if (d == DOOR_TEACH) {                                    /* the style learnt: dressed, dancing */
                mm.ms = MMS_OFF;
                mm.door = -1;
                mm.known = (uint8_t)(rm.R->region + 1u);
                mm.unsaved = 1;
                style_cast(mm.known);
                mm_go(ST_LEARNT);
            } else {                                                         /* the book */
                mm.ms = MMS_DANCE;
                mm.anim = 0;
                mm_jingle();
            }
        }
        break;
    case MMS_DANCE:
        if (++mm.anim >= 30u) {
            mm.dance = 0;
            if (mm.door == DOOR_BOOK) {
                mm.bravo_t = 45;
                mm.ms = MMS_OFF;
            } else {
                mel_end();
            }
        }
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------ the birds */
static void lock_opened(uint32_t i)
{
    uint32_t b = lock_base(rm.n) + i;
    mm.lockb[b >> 3] |= (uint8_t)(1u << (b & 7u));
    mm.unsaved = 1;
    mm.flown = 1;
    mm.flown_x = rm.R->lock[3u * i];
    mm.flown_y = rm.R->lock[3u * i + 1u];
    mu_layers(2u);                                                           /* (the noise comes in) */
    mm_siren();
    if (locks_open(rm.n) == rm.R->nlock && rm.n + 1u < IS_NROOM && IS_ROOM[rm.n + 1u].boss &&
        !mm_known(rm.R->region + 1u))
        mm.teach_next = 1;                                                   /* (the region's last bird: its style next) */
}
static int32_t lock_near(void)
{
    uint32_t i, s;
    if (mm.prog || mm.slide)
        return -1;
    for (i = 0; i < rm.R->nlock; i++) {
        int32_t x = rm.R->lock[3u * i], y = rm.R->lock[3u * i + 1u];
        if (lock_open(rm.n, i))
            continue;
        for (s = 0; s < 4u; s++)
            if (mm.cx == x + DX[s] && mm.cy == y + DY[s])
                return (int32_t)i;
    }
    return -1;
}
static void lock_sing(uint32_t i)
{
    const mm_gm_t *G = &MM_WORLD[(rm.R->level - 1u) % MM_NWORLD].gm[rm.R->lock[3u * i + 2u]];
    mel_begin((int32_t)i, G->kind == GK_A ? GK_A : GK_R, G->play, G->nplay, G->play, G->nplay);
}

/* ------------------------------------------------------------ the boss: a dance battle */
/* the dodge: the boss throws its minions, the cat walks out of their way (the keys rest), then the next phrase */
static void dodge_start(void)
{
    uint32_t r = rm.R->region % IS_NREGION, i, n, sp, seed = fm1_ms * 2654435761u;
    static const int8_t DIR[8][2] = {{16, 0}, {11, 11}, {0, 16}, {-11, 11}, {-16, 0}, {-11, -11}, {0, -16}, {11, -11}};
    n = mm.opt_lights == 0u ? 1u + r / 3u : mm.opt_lights == 1u ? 2u + r / 2u : 3u + r / 2u;
    sp = mm.opt_lights == 0u ? 14u : mm.opt_lights == 1u ? 20u : 26u;       /* px a second */
    mm.nmin = (uint8_t)(n > 6u ? 6u : n);
    for (i = 0; i < mm.nmin; i++) {
        uint32_t d = ((seed >> (i * 4u)) + i * 3u) & 7u;
        mm.minx[i] = (int16_t)((4 * IS_T + 8) * 16);
        mm.miny[i] = (int16_t)((3 * IS_T + 8) * 16);
        mm.minvx[i] = (int16_t)(DIR[d][0] * (int32_t)sp);
        mm.minvy[i] = (int16_t)(DIR[d][1] * (int32_t)sp);
    }
    mm.dodge_t0 = mm.dodge_last = fm1_ms;
    mm.dodge_ms = (fm1_ms + (mm.opt_lights == 0u ? 3000u : 4000u)) | 1u;
    mm.dodged = 1;
    mm.dodges++;
}
static void dodge_hit(void);
static void dodge_tick(void)                               /* they fly and bounce; touched: the boss laughs */
{
    uint32_t now = fm1_ms, i, dt = now - mm.dodge_last;
    int32_t cx = mm.cx * IS_T + (mm.prog ? mm.mdx * (int32_t)mm.prog : 0) + 4,
            cy = mm.cy * IS_T + (mm.prog ? mm.mdy * (int32_t)mm.prog : 0) + 4;
    if (dt > 100u)
        dt = 100u;
    mm.dodge_last = now;
    for (i = 0; i < mm.nmin; i++) {
        int32_t x = mm.minx[i] + mm.minvx[i] * (int32_t)dt / 1000, y = mm.miny[i] + mm.minvy[i] * (int32_t)dt / 1000;
        if (x < 9 * 16 || x > 71 * 16) { mm.minvx[i] = (int16_t)-mm.minvx[i]; x = clamp(x, 9 * 16, 71 * 16); }
        if (y < 9 * 16 || y > 71 * 16) { mm.minvy[i] = (int16_t)-mm.minvy[i]; y = clamp(y, 9 * 16, 71 * 16); }
        mm.minx[i] = (int16_t)x;
        mm.miny[i] = (int16_t)y;
        if (now - mm.dodge_t0 > 700u && !mm.test_safe) {
            int32_t dx = x / 16 - cx, dy = y / 16 - cy;
            if (dx * dx + dy * dy < 14) {                                   /* (2.7.5: really on the cat) */
                dodge_hit();
                return;
            }
        }
    }
}
static void battle_sing(void)
{
    const is_ph_t *P = &IS_BOSS_PH[rm.R->region % IS_NREGION][mm.ph % 8u];
    if (mm.ph >= IS_BOSS_N[rm.R->region % IS_NREGION]) {                     /* all of them: the style finishes it */
        mel_chord(DOOR_FINISH, style_chord(rm.R->region + 1u));
        return;
    }
    mel_begin(DOOR_BOSS, GK_R, P->k, P->n, P->k, P->n);
    if (mm.boss_help && mm.opt_lights == 0u)                /* (FACILE, missed: the keys light one by one and wait) */
        mm.errs = 1;
}
static void battle_phrase_won(void)                       /* 2.8.3: a phrase played back, then the boss throws its */
{                                                          /* minions and the cat dodges them, then the next phrase */
    mm.ph++;
    mm.boss_help = 0;
    mm.boss_hit = 16;
    mm.dance = 1;
    mm_jingle();
    mm.dodged = 0;                                         /* (a dodge owed) */
    mm.battle_ms = fm1_ms + 1300u;
}
static void life_lost(void)                                /* touched: DIFFICILE, a life (none left: from the start) */
{
    mm.clean = 0;
    if (mm.opt_lights < 2u || mm.over_ms)
        return;
    if (mm.lives)
        mm.lives--;
    mm.unsaved = 1;
    if (!mm.lives)
        mm.over_ms = fm1_ms | 1u;
}
static void dodge_hit(void)                                /* touched: FACILE, the dodge again; NORMAL, the phrase just */
{                                                          /* won again; DIFFICILE, from the first one and a life */
    if (mm.opt_lights >= 2u)
        mm.ph = 0;
    else if (mm.opt_lights == 1u && mm.ph)
        mm.ph--;
    mm.dodged = mm.opt_lights == 0u ? 0u : 1u;
    life_lost();
    mm.dodge_ms = 0;
    mm.nmin = 0;
    mm.dodge_hits++;
    mm.hurt = 20;
    mm.boss_laugh = 30;
    mm.ms = MMS_OFF;
    mm.door = -1;
    mv_stop();
    mm_ouch();                                             /* (2.7.5: a touch sounds like a touch, "aie"; the */
    mm.battle_ms = fm1_ms + 1500u;                         /* winding-down "haaa" is for a wrong note) */
}
static void battle_miss(void)                                                /* a wrong note: from the first phrase */
{
    if (mm.opt_lights)                                                       /* (FACILE: that phrase again, */
        mm.ph = 0;                                                           /*  now note by note) */
    else
        mm.boss_help = 1;
    mm.boss_laugh = 30;
    mm.ms = MMS_OFF;
    mm.door = -1;
    mv_stop();
    mm_pullup();
    mm.battle_ms = fm1_ms + 1500u;
}

/* ------------------------------------------------------------ the styles */
static int near_crossing(void)
{
    uint32_t s;
    if (!rm.R->obst || obst_open(rm.n))
        return 0;
    for (s = 0; s < 4u; s++)
        if (mm.cx == rm.R->ox + DX[s] && mm.cy == rm.R->oy + DY[s])
            return 1;
    return 0;
}
static void style_cast(uint32_t s)
{
    mm.style = (uint8_t)s;
    mm.style_t = STYLE_T;
    if (s == SY_ROCK || s == SY_PUNK)
        mm.shake = 10;
    mu_layers(mu.layers);                                                    /* (the music's chords make room) */
    mm.groove_wait = (uint8_t)(s + 1u);                                      /* (its riff: on the next beat) */
    mm.groove_idx = trk[3].seq_idx;
    mm.groove_ms = fm1_ms;
    if (!song.playing) {
        mm.groove_wait = 0;
        style_groove(s);
    }
    if (mm.st == ST_PLAY && rm.R->obst == s && near_crossing() && !mm.prog) {
        uint32_t b = obst_base(rm.n);
        mm.obstb[b >> 3] |= (uint8_t)(1u << (b & 7u));
        mm.unsaved = 1;
        mm.hint_t = 0;
    }
}
/* the keys held now: a style's chord, once a press */
static void chord_watch(void)
{
    uint32_t held = fm1_in.notes, s;
    if (!held) {
        mm.chord_latch = 0;
        return;
    }
    if (mm.chord_latch || mm.ms != MMS_OFF || mm.st != ST_PLAY || mm.slide || mm.battle)
        return;
    for (s = 1; s < SY_COUNT; s++)
        if (mm_known(s) && held == style_chord(s)) {
            mm.chord_latch = 1;
            style_cast(s);
            return;
        }
}

/* ------------------------------------------------------------ the cat walks */
static void hurt(void)
{
    if (mm.test_safe)
        return;
    life_lost();
    mm.hurt = 30;
    mm.cx = (int8_t)rm.ex;
    mm.cy = (int8_t)rm.ey;
    mm.prog = 0;
    mm.mdx = mm.mdy = 0;
    mm.qx = mm.qy = 0;
    mm.freeze = 2;
    mel_end();
    mm_ouch();
}
static int en_touch(void)
{
    uint32_t i;
    if (mm.style_t)                                                          /* (dancing: harmless) */
        return 0;
    int32_t tx = mm.cx + (mm.prog ? mm.mdx : 0), ty = mm.cy + (mm.prog ? mm.mdy : 0);
    for (i = 0; i < rm.nen; i++)
        if ((rm.en[i].x == mm.cx && rm.en[i].y == mm.cy) || (rm.en[i].x == tx && rm.en[i].y == ty))
            return 1;
    return 0;
}
static void slide_start(int32_t side);
static int try_step(int32_t dx, int32_t dy)
{
    int32_t x = mm.cx + dx, y = mm.cy + dy;
    mm.face = (uint8_t)(dx < 0 ? 0 : dx > 0 ? 1 : dy < 0 ? 2 : 3);
    if (x < 0 || y < 0 || x > 9 || y > 9)
        return 0;
    if (mm.battle && (x == 0 || y == 0 || x == 9 || y == 9))                /* (a battle: no way out) */
        return 0;
    if (!passable(x, y)) {
        mm.bump = 6;
        if (tile_at(x, y) == TI_OBST && rm.R->obst) {
            mm.hint = rm.R->obst;
            mm.hint_t = 60;
        }
        return 0;
    }
    mm.mdx = (int8_t)dx;
    mm.mdy = (int8_t)dy;
    mm.prog = 1;
    return 1;
}
static void mm_move(void)
{
    if (mm.bump)
        mm.bump--;
    if (mm.hint_t)
        mm.hint_t--;
    if (mm.prog) {
        mm.prog = (uint8_t)(mm.prog + 2u);
        mm.step = (uint8_t)((mm.prog / 4u) & 1u);
        if (mm.prog >= IS_T + 1) {
            int32_t s;
            mm.cx = (int8_t)(mm.cx + mm.mdx);
            mm.cy = (int8_t)(mm.cy + mm.mdy);
            mm.prog = 0;
            if (tile_at(mm.cx, mm.cy) == TI_DOOR || tile_at(mm.cx, mm.cy) == TI_BGATE)
                for (s = 0; s < 4; s++)
                    if ((s == 0 && mm.cx == 0) || (s == 1 && mm.cx == 9) || (s == 2 && mm.cy == 0) || (s == 3 && mm.cy == 9)) {
                        slide_start(s);
                        return;
                    }
        }
        return;
    }
    if (mm.qx) {
        int32_t s = mm.qx > 0 ? 1 : -1;
        mm.qx = (int8_t)(mm.qx - s);
        if (!try_step(s, 0))
            mm.qx = 0;
    } else if (mm.qy) {
        int32_t s = mm.qy > 0 ? 1 : -1;
        mm.qy = (int8_t)(mm.qy - s);
        if (!try_step(0, s))
            mm.qy = 0;
    }
}
static void en_beat(void)
{
    uint32_t i;
    mm.beat++;
    if (mm.freeze) {
        mm.freeze--;
        return;
    }
    if (mm.ms != MMS_OFF || mm.dance || mm.style_t)                          /* (a style: they dance instead) */
        return;
    for (i = 0; i < rm.nen; i++) {
        int32_t x = rm.en[i].x, y = rm.en[i].y, k;
        for (k = 0; k < 2; k++) {
            int32_t nx = x + (rm.en[i].axis ? rm.en[i].dir : 0), ny = y + (rm.en[i].axis ? 0 : rm.en[i].dir);
            int32_t v = rm.en[i].axis ? nx : ny;
            if (v >= rm.en[i].lo && v <= rm.en[i].hi && en_floor(nx, ny)) {
                rm.en[i].x = (int8_t)nx;
                rm.en[i].y = (int8_t)ny;
                break;
            }
            rm.en[i].dir = (int8_t)-rm.en[i].dir;
        }
    }
}

/* ------------------------------------------------------------ changing screen */
#define SLIDE_T 10u
static void slide_start(int32_t side)
{
    int32_t to = side == (int32_t)rm.R->side_out ? (int32_t)rm.n + 1 : side == (int32_t)rm.R->side_in ? (int32_t)rm.n - 1 : -1;
    int change;
    if (to < 0 || to >= IS_NROOM)
        return;
    mel_end();
    if (mu.tune)
        mu_tune(0);
    change = song_of((uint32_t)to) != song_of(rm.n) || IS_ROOM[to].boss != rm.R->boss;
    mm.slide_from = rm.n;
    mm.slide_side = (uint8_t)side;
    mm.slide = SLIDE_T;
    mm.qx = mm.qy = 0;
    room_enter((uint32_t)to, side == 0 ? 1 : side == 1 ? 0 : side == 2 ? 3 : 2);
    if (change)                                                              /* the music changes: kept meanwhile */
        game_save_quiet();
    else
        mm.unsaved = 1;
}

/* ------------------------------------------------------------ the states */
static void mm_go(uint32_t st)
{
    mm.st = (uint8_t)st;
    mm.t0 = fm1_ms;
    mm.dirty = 1;
    if (st == ST_END)
        mm.end_f = 0;
}
static void mm_play_from_save(void)
{
    uint32_t n = MMS[0] == 'J' && MMS[1] < IS_NROOM ? MMS[1] : 0u;
    game_read();
    mm_sound(mm.pad);                                      /* (the keys' own sound back: the theme had it) */
    room_enter(n, -1);
    mm.region_seen = rm.R->region;
    mm_go(ST_INTRO);
}
static void mm_new_game(void)
{
    game_reset();
    mm_sound(mm.pad);
    room_enter(0, -1);
    mm.region_seen = 0;
    game_write();
    mm_save();
    mm_go(ST_INTRO);
}
/* the title's choices: CONTINUER (a game kept), NOUVEAU / COMMENCER, STUDIO */
enum { TI_CONT, TI_NEW, TI_STUDIO };
static uint32_t title_n(void) { return mm.saved ? 3u : 2u; }
static uint32_t title_item(uint32_t i) { return mm.saved ? i : i + 1u; }
static void studio_enter(void);
static void studio_level(uint32_t t);
static void mm_theme_at(uint32_t from);
static void mm_theme(void) { mm_theme_at(0); }
static void mm_theme_at(uint32_t from)                     /* the title's theme: four parts, the studio's 8-bit sounds; */
{                                                          /* from: its tune starts that many steps in (the show) */
    static mm_ev_t rot[64];
    uint32_t t;
    mu.song = 0xFF;                                        /* (the next room loads its own music) */
    mu.custom = 0;
    mu.tune = 0;
    transport_req = 2;
    for (t = 0; t < 4u; t++) {
        track_t *k = &trk[t];
        if (t == 0u) {                                     /* the tune: on the keys' own sound (PRESETS changes both) */
            mm_sound(mm.pad);
        } else {
            fm1_irq_off();
            k->eng_req = ENGI_LOFI;
            fm1_irq_on();
            apply_preset_to(k, 5u + TH_PART[t].snd);
        }
        k->p[P_AMODE] = 0;
        k->p[P_CHRD] = CH_OFF;
        k->p[P_QUANT] = QN_OFF;
        k->p[P_TRANS] = 0;
        k->p[P_DLY] = 0;
        k->p[P_REV] = 0;
        k->p[P_SSWING] = 0;
        if (t == 0u && from) {
            uint32_t e;
            for (e = 0; e < TH_PART[0].nev && e < 64u; e++) {
                rot[e] = TH_PART[0].ev[e];
                rot[e].step = (uint8_t)((rot[e].step + 64u - from % 64u) % 64u);
            }
            mu_fill(k, rot, e, TH_PART[0].nstep, 2);
        } else {
            mu_fill(k, TH_PART[t].ev, TH_PART[t].nev, TH_PART[t].nstep, 2);
        }
        if (t)
            studio_level(t);
        if (!mm.opt_music) {
            k->p[P_LEVEL] = 0;
            k->p[P_MUTE] = 1;
        }
    }
    song.g[G_BPM] = MM_THEME_BPM;
    song.g[G_SWING] = 0;
    transport_req = 1;
    mm.theme_ms = fm1_ms;
}
static void mm_theme_parts(uint32_t all)                   /* the switched-on show: the arpeggios alone, then the rest */
{
    uint32_t t;
    for (t = 1; t < 4u; t++) {
        if (all && mm.opt_music) {
            studio_level(t);
        } else {
            trk[t].p[P_LEVEL] = 0;
            trk[t].p[P_MUTE] = 1;
        }
    }
}
static void mm_title(void)
{
    mel_end();
    mm.dance = 0;
    mm.lis = 0;
    mm.slide = 0;
    mm.style_t = 0;
    mm.pick = 0;
    mu.song = 0xFF;                                                          /* (the studio may have changed the parts) */
    song.sel = 0;
    mm_sound(mm.pad);
    room_enter(mm.saved && MMS[1] < IS_NROOM ? MMS[1] : 0u, -1);
    mm.battle = 0;
    mm_go(ST_TITLE);
    mm_theme();
}

static void m1_say(const char *lab, const char *val)
{
    (void)val;
    mm.tag = lab;
    mm.tag_ms = fm1_ms | 1u;
}

static void m1_init(void)
{
    uint32_t k, i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < P_E0; i++)
            if (param_kept(i))
                trk[k].p[i] = TP[i].def;
        track_defaults_steps(&trk[k]);
    }
    song.octave = 0;
    song.rec = 0;
    fm1_led_dim_level(0);
    for (k = 1; k < NTRK; k++)
        trk[k].p[P_LEVEL] = 0;
    song.sel = 0;
    song.g[G_RTYPE] = 0;
    song.g[G_DTIME] = 1;
    song.g[G_DMIX] = 100;
    song.g[G_CLOCK] = 0;
    if (MMG[MMG_MAGIC] == 'Z') {
        mm.opt_lights = MMG[MMG_OPTV] == 2u ? (uint8_t)(MMG[MMG_LIGHTS] % 3u) : 1u;   /* (2.2: the difficulty) */
        mm.opt_music = MMG[MMG_OPTV] >= 1u ? (uint8_t)(MMG[MMG_MUSIC] % 5u) : 2u;
        mm.pad = (uint8_t)(MMG[MMG_SNDV] == 3u ? MMG[MMG_PAD] % MM_NSND : 0u);
    } else {
        mm.opt_music = 2;
        mm.opt_lights = 1;
        mm.pad = 0;
    }
    mm.opt_mel = (MMS[31] & 0xF0u) == 0xA0u ? (uint8_t)((MMS[31] & 15u) % 5u) : 2u;
    mm.lang = (MMS[30] & 0xF0u) == 0xB0u ? (uint8_t)(MMS[30] & 1u) : 0u;
    mm_sound(mm.pad);
    mm.st_slot = (uint8_t)((MMS[26] & 0xF0u) == 0xC0u ? MMS[26] & 3u : 0u);
    mm.parts = (uint8_t)((MMS[16] & 0xC0u) == 0x80u ? MMS[16] & 0x3Fu : 0u);
    if (MMS[29] != mm_stamp()) {                                             /* a firmware installed: the game from the */
        uint32_t i;                                                          /* start (the options, the songs: kept) */
        for (i = 0; i < 29u; i++)
            if ((i < 20u || i > 26u) && i != 16u)                            /* (the regions', bosses' studio songs, the
                                                                              *  studio's song, the scores: kept) */
                MMS[i] = 0;
        MMS[29] = mm_stamp();
        mm_save();
    }
    mm.st_slot = (uint8_t)((MMS[26] & 0xF0u) == 0xC0u ? MMS[26] & 3u : 0u);   /* the studio opens on the song left */
    mm.saved = MMS[0] == 'J';
    if (mm.saved)
        game_read();
    mm.active_ms = fm1_ms;
    mm.tick_ms = fm1_ms;
    mm_title();
    transport_req = 2;                                                       /* switched on: the show first */
    mu.song = 0xFF;
    mm.splash_f = 0;
    mm_go(ST_SPLASH);
}

static void studio_sound(int32_t s);
static void studio_keys(uint32_t keys);
static void mm_keys(uint32_t keys)
{
    if (mm.st == ST_STUDIO) {
        studio_keys(keys);
        return;
    }
    if (mm.dodge_ms)                                                         /* (dodging: the keys rest) */
        return;
    if ((mm.st == ST_PLAY || mm.st == ST_TEACH || mm.st == ST_BOOK) && mm.ms != MMS_OFF) {
        mel_keys(keys);
        return;
    }
    switch (mm.st) {
    case ST_SPLASH:
        mm_title();
        return;
    case ST_TITLE:
        switch (title_item(mm.pick)) {
        case TI_CONT: mm_play_from_save(); break;
        case TI_NEW: mm_new_game(); break;
        default: studio_enter(); break;
        }
        return;
    case ST_INTRO: if (fm1_ms - mm.t0 > 400u) mm_go(ST_PLAY); return;
    case ST_END: if (fm1_ms - mm.t0 > END_FIN_MS + 1500u) mm_title(); return;   /* (the end: a button, once FIN) */
    case ST_DONE:
        if (fm1_ms - mm.t0 > 3000u)
            mm.t0 = fm1_ms - mu_tune_ms() - 700u;
        return;
    default: break;
    }
}

static uint32_t book_style(void) { return mm.book_sel >= 1u && mm.book_sel <= mm_nstyle() ? mm.book_sel : 0u; }
static void book_play(void)
{
    uint32_t s = book_style();
    if (s)
        mel_chord(DOOR_BOOK, style_chord(s));
}
static void book_close(void)
{
    mel_end();
    mm.st = mm.prev;
    mm.dirty = 1;
    room_music();
}

static void studio_btn(uint32_t b);
static void studio_tick(void);
static uint32_t studio_lit(void);
static void mm_btn(uint32_t b, int down)
{
    if (!down) {
        if (b == B_HOME)
            mm.home_down = 0;
        return;
    }
    if (mm.st == ST_SPLASH) {                                                /* (a button: straight to the title) */
        mm_title();
        return;
    }
    if (mm.st == ST_STUDIO && b != B_HOME && b != B_LFO) {
        studio_btn(b);
        return;
    }
    switch (b) {
    case B_LFO:
        mm.diag ^= 1u;
        mm.dirty = 1;
        break;
    case B_PLAY:
        if (mm.st == ST_TITLE) {
            mm_keys(1u << 7);
        } else if (mm.st == ST_BOOK && mm.ms == MMS_OFF) {
            book_play();
        } else if ((mm.st == ST_PLAY || mm.st == ST_TEACH || mm.st == ST_BOOK) &&
                   (mm.ms == MMS_LISTEN || mm.ms == MMS_SING)) {
            mv_stop();
            mm.ms = MMS_WAIT;
            mm.mt = fm1_ms - 300u;
            mm.pos = 0;
        } else if (mm.st == ST_INTRO) {
            mm_go(ST_PLAY);
        }
        break;
    case B_SEQ:
        if (mm.st == ST_BOOK) {
            book_close();
        } else if (mm.st == ST_PLAY && !mm.slide && !mm.battle && mm.ms != MMS_OPEN && mm.ms != MMS_DANCE) {
            mel_end();
            mm.prev = mm.st;
            mm.lis = 0;
            mm.book_sel = (uint8_t)(mm_nstyle() ? 1u : 0u);
            mm.bravo_t = 0;
            mu_layers(0);
            mm_go(ST_BOOK);
        }
        break;
    case B_ENV:
        if (mm.st == ST_TITLE) {
            mm.opt_sel = 0;
            mm_go(ST_OPT);
        } else if (mm.st == ST_OPT) {
            mm_save();
            mm_go(ST_TITLE);
        }
        break;
    case B_SAVE:
        if (mm.st == ST_PLAY && !mm.slide) {
            game_save_now();
            mm.tag = TR("SAUVE !", "SAVED !");
            mm.tag_ms = fm1_ms | 1u;
        }
        break;
    case B_HOME:
        if (mm.st == ST_BOOK) {
            book_close();
            break;
        }
        if (mm.st == ST_OPT) {
            mm_save();
            mm_go(ST_TITLE);
            break;
        }
        mm.home_down = 1;
        mm.home_ms = fm1_ms;
        break;
    default:
        break;
    }
}

static void studio_knob(uint32_t axis, int32_t s);
static void mm_knob(uint32_t axis, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1;
    switch (mm.st) {
    case ST_STUDIO:
        studio_knob(axis, s);
        break;
    case ST_TITLE:
        mm.pick = (uint8_t)clamp((int32_t)mm.pick + d, 0, (int32_t)title_n() - 1);
        mm.dirty = 1;
        break;
    case ST_OPT:
        if (axis == 1u)
            mm.opt_sel = (uint8_t)clamp((int32_t)mm.opt_sel + d, 0, 4);
        else if (mm.opt_sel == 4u)
            ;                                                                /* (TOUT EFFACER: a key held 3 s) */
        else if (mm.opt_sel == 0u)
            mm.opt_lights = (uint8_t)clamp((int32_t)mm.opt_lights + d, 0, 2);
        else if (mm.opt_sel == 3u)
            mm.lang = (uint8_t)(d > 0 ? 1u : 0u);
        else if (mm.opt_sel == 1u) {
            mm.opt_music = (uint8_t)clamp((int32_t)mm.opt_music + d, 0, 4);
            mu_layers(2);
        } else {
            static const uint32_t K[3] = {1u << 0, 1u << 4, 1u << 7};
            mm.opt_mel = (uint8_t)clamp((int32_t)mm.opt_mel + d, 0, 4);
            mm_sound(mm.pad);
            mv_start(K, 3, 180, 60, 0);
        }
        break;
    case ST_BOOK:
        if (mm.ms == MMS_OFF && mm_nstyle())
            mm.book_sel = (uint8_t)clamp((int32_t)mm.book_sel + d, 1, (int32_t)mm_nstyle());
        break;
    case ST_PLAY:
        if (mm.ms == MMS_OPEN || mm.ms == MMS_DANCE || mm.dance || mm.slide || mm.hurt > 20u ||
            (mm.battle && !mm.dodge_ms))
            break;
        if (axis == 1u)
            mm.qx = (int8_t)clamp(mm.qx + d, -3, 3);
        else if (axis == 2u)
            mm.qy = (int8_t)clamp(mm.qy - d, -3, 3);
        break;
    default:
        break;
    }
}

/* SAVE, the options: the music stops a moment for the flash (the rest is written when the music changes anyway) */
static void mm_persist(void)
{
#if FELUCCA_FLASH
    uint32_t now = fm1_ms;
    if (mm.slide)
        return;
    if (mm.flush) {
        if (!persist_pending || now - mm.flush_ms > 2500u) {
            mm.flush = 0;
            mm.flush_ms = persist_pending ? now | 1u : 0u;
            transport_req = 1;
        }
        return;
    }
    if (!persist_pending || !flash_ok || mu.tune || mm.st == ST_DONE || mm.st == ST_END || mm.st == ST_OPT ||
        (mm.flush_ms && now - mm.flush_ms < 20000u) || now - mm.save_ms < 1500u)
        return;
    if (mv.busy || mm.dance || !(mm.ms == MMS_OFF || mm.ms == MMS_LISTEN))
        return;
    if (transport_req == 1u)
        return;
    mm.flush = 1;
    mm.flush_ms = now;
    transport_req = 2;
#endif
}

/* TOUT EFFACER: the game from the start, the four songs gone (their default styles back), the options as new */
static void mm_erase_all(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        project_erase(i);
    for (i = 2; i < 24u; i++)                                                /* (the miaors' chords: as they were) */
        MMC[i] = 0;
    for (i = 0; i < 29u; i++)
        MMS[i] = 0;
    MMS[29] = mm_stamp();
    mm.saved = 0;
    mm.opt_lights = 1;
    mm.opt_music = 2;
    mm.opt_mel = 2;
    mm.lang = 0;
    mm.pad = 0;
    mm.st_slot = 0;
    mm.parts = 0;
    mm.erase_go = 0;
    mm.erase_ms = 0;
    game_reset();
    mm_save();
    mm_title();
    mm.tag = TR("TOUT EST EFFACE", "ALL ERASED");
    mm.tag_ms = fm1_ms | 1u;
}
static void mm_tick(void)
{
    uint32_t now = fm1_ms;
    mm.tick++;
    mm_persist();
    chord_watch();
    if (mm.diag && !(mm.tick & 7u))
        mm.dirty = 1;
    if (mm.lis && mv.busy)
        mm.lis_ms = now;
    else if (mm.lis && now - mm.lis_ms > 1500u)
        mm.lis_last = mm.lis, mm.lis = 0;
    if (mm.pullup_ms && (int32_t)(now - mm.pullup_ms) >= 0) {               /* the rewind: from the top */
        mm.pullup_ms = 0;
        transport_req = 1;
    }
    if (mm.style_t && !--mm.style_t)
        mu_layers(mu.layers);                                                /* (the style done: the chords back) */
    if (mm.groove_wait) {                                                    /* the style's riff, on the beat */
        uint32_t u = (mm.groove_wait - 1u == SY_PUNK || mm.groove_wait - 1u == SY_TECHNO) ? 1u : 2u;
        uint16_t ix = trk[3].seq_idx;
        if (trk[3].p[P_SDIV] < 2)
            u = 1u;
        if (!song.playing || now - mm.groove_ms > 600u || (ix != mm.groove_idx && ix % u == 0u)) {
            style_groove(mm.groove_wait - 1u);
            mm.groove_wait = 0;
        }
        mm.groove_idx = ix;
    }
    if (mm.bravo_t) mm.bravo_t--;
    if (mm.dance && ++mm.dance > 40u && mm.st == ST_PLAY && mm.ms == MMS_OFF) mm.dance = 0;
    if (mm.hurt) mm.hurt--;
    if (mm.boss_hit) mm.boss_hit--;
    if (mm.boss_laugh) mm.boss_laugh--;
    if (mm.flown && ++mm.flown > 40u)
        mm.flown = 0;
    switch (mm.st) {
    case ST_INTRO:
        if (now - mm.t0 >= 2400u)
            mm_go(ST_PLAY);
        break;
    case ST_PLAY: {
        {                                                                    /* 2.8: a hidden score, picked up */
            uint32_t r = rm.R->region % 6u;
            if (!((mm.parts >> r) & 1u) && MM_PART[r][0] == rm.n && !mm.prog && !mm.slide &&
                mm.cx == MM_PART[r][1] && mm.cy == MM_PART[r][2]) {
                static const uint8_t TUNE[5] = {7, 11, 14, 19, 23};
                mm.parts |= (uint8_t)(1u << r);
                mm.part_new = (uint8_t)(r + 1u);
                mm.part_ms = now | 1u;
                mv_keys(TUNE, 5, 90, 20);
                {
                    static char b[16];
                    uint32_t i, n = 0;
                    for (i = 0; i < 6u; i++) n += (mm.parts >> i) & 1u;
                    str_cpy(b, "PARTITION 0/6", sizeof b);
                    b[10] = (char)('0' + n);
                    mm.tag = b;
                }
                mm.tag_ms = now | 1u;
                mm.unsaved = 1;
                mm_save();
            }
        }
        if (mm.part_ms && now - mm.part_ms >= 1700u) {                       /* ... then what it gives the studio */
            mm.part_ms = 0;
            mm.tag = part_reward(mm.part_new - 1u);
            mm.tag_ms = now | 1u;
        }
        if (mm.over_ms && now - mm.over_ms >= 1800u) {                       /* no life left: all again */
            mm.over_ms = 0;
            mel_end();
            mm.battle = 0;
            mm_new_game();
            mm.tag = "GAME OVER";
            mm.tag_ms = fm1_ms | 1u;
            break;
        }
        int32_t d;
        if (mm.unsaved && !mm.slide && !mm.battle && mm.ms == MMS_OFF && !mm.style_t &&
            (int32_t)(now - mm.active_ms) > 8000) {                         /* left alone a while: kept (it may go off) */
            game_write();
            mm_save();
        }
        if (mm.slide) {
            if (!--mm.slide) {
                room_music();
                mm.beat_ms = now + mu_beat_len();
                mm.battle_ms = now + 1800u;
                if (rm.R->region != mm.region_seen) {
                    mm.region_seen = rm.R->region;
                    mm.clean = 1;                                    /* (a new region: untouched so far) */
                    mm_go(ST_INTRO);
                }
            }
            break;
        }
        if ((int32_t)(now - mm.beat_ms) >= 0) {
            mm.beat_ms += mu_beat_len();
            if ((int32_t)(now - mm.beat_ms) > 2000)
                mm.beat_ms = now + mu_beat_len();
            en_beat();
            if (en_touch())
                hurt();
        }
        mel_tick();
        if (mm.restart_ms && (int32_t)(now - mm.restart_ms) >= 0) {
            mm.restart_ms = 0;
            room_music();
        }
        if (mm.ms == MMS_OFF && mm.teach_next) {                             /* the region's last bird: its style */
            mm.teach_next = 0;
            mm_go(ST_TEACH);
            mel_chord(DOOR_TEACH, style_chord(rm.R->region + 1u));
            break;
        }
        if (mm.battle) {                                                     /* the boss dances, the cat answers */
            if (mm.dodge_ms) {                                               /* (between: the cat dodges) */
                mm_move();
                dodge_tick();
                if (mm.dodge_ms && (int32_t)(now - mm.dodge_ms) >= 0) {     /* (dodged: the next phrase) */
                    mm.dodge_ms = 0;
                    mm.nmin = 0;
                    mm.qx = mm.qy = 0;
                    mm.battle_ms = now + 700u;
                }
                break;
            }
            mm.qx = mm.qy = 0;
            if (!mm.vs_done && !mm.slide && mm.ph == 0u) {                   /* its card: CAT VS BOSS */
                mm.vs_done = 1;
                mm.vs_ms = (now + 2200u) | 1u;
                mm.battle_ms = now + 2500u;
                mm.shake = 8;
            }
            if (mm.vs_ms && (int32_t)(now - mm.vs_ms) >= 0)
                mm.vs_ms = 0;
            if (mm.ms == MMS_OFF && (int32_t)(now - mm.battle_ms) >= 0) {
                if (!mm.dodged)
                    dodge_start();
                else
                    battle_sing();
            }
            break;
        }
        if (mm.ms != MMS_OPEN && mm.ms != MMS_DANCE && mm.hurt < 20u) {
            mm_move();
            if (!mm.slide && en_touch())
                hurt();
        }
        if (mm.slide)
            break;
        d = lock_near();
        if (mm.ms == MMS_OFF && d >= 0 && !mm.lis && !mm.hurt) {
            lock_sing((uint32_t)d);
        } else if ((mm.ms == MMS_WAIT || mm.ms == MMS_SING || mm.ms == MMS_LISTEN) && mm.door >= 0 && d != mm.door) {
            mel_end();
        }
        break;
    }
    case ST_DONE:
        if (now - mm.t0 >= mu_tune_ms() + 700u) {
            mm.dance = 0;
            mu_tune(0);
            if (rm.R->region + 1u < IS_NREGION) {
                game_save_quiet();                                           /* (the music changes: kept) */
                mm.restart_ms = now + 500u;
                mm_go(ST_PLAY);
            } else {
                game_save_quiet();
                mm_go(ST_END);
            }
        }
        break;
    case ST_TEACH:
        mel_tick();
        break;
    case ST_LEARNT:
        if (now - mm.t0 >= 4000u) {
            mm.style_t = 0;
            mu_layers(mu.layers);
            mm_go(ST_PLAY);
        }
        break;
    case ST_BOOK:
        mel_tick();
        break;
    case ST_END: {                                                           /* the moon: the arpeggios, a bird a */
        static const uint8_t CHIRP[6] = {3, 5, 8, 10, 13, 15};               /* note (F#), then the whole theme */
        uint32_t t = now - mm.t0, i;
        if (!mm.dance)
            mm.dance = 1;
        if (!(mm.end_f & 1u)) {
            mm.end_f |= 1u;
            mm_theme_at(32);
            mm_theme_parts(0);
        }
        for (i = 0; i < 6u; i++)
            if (t >= 700u + i * 450u && !((mm.end_f >> (i + 2u)) & 1u)) {
                uint32_t k = 1u << CHIRP[i];
                mm.end_f |= (uint16_t)(1u << (i + 2u));
                mv_start(&k, 1, 160, 0, 0xFFFFu);
            }
        if (t >= 2u * END_BAR && !(mm.end_f & 2u)) {
            mm.end_f |= 2u;
            mm_theme();                                                      /* (all together, from bar 1) */
        }
        if (t >= END_FIN_MS + 20000u || (t >= END_FIN_MS + 1500u && fm1_in.notes))
            mm_title();
        break;
    }
    case ST_STUDIO:
        studio_tick();
        break;
    case ST_SPLASH: {                                                        /* the fanfare with the letters (2.6.8: in F#, */
        static const uint32_t FAN[11] = {1u << 7, 1u << 11, 1u << 14, 1u << 19, 1u << 23, 1u << 26,   /* the theme's key), */
                                         1u << 14, 1u << 19, 1u << 23, 1u << 26, 1u << 23};           /* the theme's */
        static const uint32_t HERO[2] = {1u << 7 | 1u << 11 | 1u << 14 | 1u << 19, 1u << 19 | 1u << 23 | 1u << 26};
        uint32_t t = now - mm.t0, f[11], i;                                  /* arpeggios alone, the rest with the title */
        if (t >= 1300u && !(mm.splash_f & 1u)) {
            mm.splash_f |= 1u;
            for (i = 0; i < 11u; i++) f[i] = tx_by(FAN[i], -6);
            mv_start(f, 11, 110, 40, 0xFFFFu);
        }
        if (t >= 3000u && !(mm.splash_f & 2u)) {
            mm.splash_f |= 2u;
            for (i = 0; i < 2u; i++) f[i] = tx_by(HERO[i], -6);
            mv_start(f, 2, 700, 60, 0xFFFFu);
        }
        if (t >= SPLASH_TUNE_MS && !(mm.splash_f & 4u)) {                    /* the theme's last two bars of arpeggios */
            mm.splash_f |= 4u;
            mm_theme_at(32);
            mm_theme_parts(0);
        }
        if ((mm.splash_f & 4u) && now - mm.theme_ms >= 2u * 4u * 60000u / MM_THEME_BPM) {
            mm_theme();                                                      /* bar 1: everything, the title */
            mm_go(ST_TITLE);
        }
        break;
    }
    case ST_OPT:
        if (mm.opt_sel == 4u && fm1_in.notes && !mm.erase_go) {              /* TOUT EFFACER: a key held 3 s */
            if (!mm.erase_ms)
                mm.erase_ms = now | 1u;
            else if (now - mm.erase_ms >= 3000u) {
                mm.erase_go = 1;
                transport_req = 2;
            }
        } else if (!mm.erase_go) {
            mm.erase_ms = 0;
        }
        if (mm.erase_go && !song.playing && transport_req != 1u)
            mm_erase_all();
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------ the studio: Felucca's sequencer, on the chip */
/* four 8-bit parts: the melody (a pulse), the chords (a thin pulse), the bass (the wave), the drums
 * (the noise); 16 steps each (16ths). K1 the step, K2 the part, a key (or a chord) writes the step and goes on, EDIT
 * clears it, SCL twice clears the part, K3 the tempo, K4 a style's accompaniment (chords, bass, drums), PLAY plays,
 * REC writes the keys as it plays, SAVE keeps the song (one of Felucca's four projects), ARP the next song. It follows
 * a MIDI clock (USB or TRS: a drum machine, a DAW) by itself, and its notes go out on USB MIDI. */
static const uint8_t ST_SND[4] = {5, 6, 8, 10};           /* eng_lofi.c: MM CARRE, MM FIN, MM BASSE, MM BRUIT */
static const int16_t ST_DB[4] = {-120, -160, -100, -120};  /* their levels, dB x10 from the default */
static uint8_t st_put_pending;
enum { STM_JAM, STM_STEP, STM_REC };
static uint32_t st_len(uint32_t t)                         /* the part's length: 16, 32, 48 or 64 steps */
{
    int32_t l = trk[t & 3u].p[P_SLEN];
    return l < 16 ? 16u : l > 64 ? 64u : (uint32_t)l & ~15u;
}                             /* a step written: the cursor goes on when the keys are up */
static void studio_level(uint32_t t)
{
    int32_t want = LEVEL_DB_X10[clamp(TP[P_LEVEL].def, 0, 127)] + ST_DB[t & 3u], i, best = 1;
    for (i = 1; i < 128; i++)
        if (LEVEL_DB_X10[i] <= want)
            best = i;
    trk[t].p[P_LEVEL] = (int16_t)best;
    trk[t].p[P_MUTE] = 0;
}
static void studio_part(uint32_t t)                        /* its sound, its sequence's frame */
{
    track_t *k = &trk[t];
    mm.st_snd[t] = (uint8_t)(ST_SND[t] - 5u);
    fm1_irq_off();
    k->eng_req = ENGI_LOFI;
    fm1_irq_on();
    apply_preset_to(k, ST_SND[t]);
    k->p[P_AMODE] = 0;
    k->p[P_CHRD] = CH_OFF;
    k->p[P_QUANT] = QN_OFF;
    k->p[P_TRANS] = 0;
    k->p[P_DLY] = 0;
    k->p[P_REV] = 0;
    k->p[P_SLEN] = 16;
    k->p[P_SDIV] = 2;
    k->p[P_SGATE] = 100;
    studio_level(t);
}
static void st_set(uint32_t t, uint32_t i, const uint8_t *notes, uint32_t n, uint32_t len)
{
    step_t *s = &trk[t].step[i % NSTEP];
    uint32_t k;
    s->time = n ? ST_NOTE : ST_REST;
    s->n = (uint8_t)(n > 4u ? 4u : n);
    s->vel = 100;
    s->flags = 0;
    s->hit = s->acc = 0;
    s->probability = 0;
    for (k = 0; k < 4u; k++)
        s->note[k] = k < s->n ? notes[k] : 0u;
    for (k = 1; k < len && i + k < st_len(t); k++)
        trk[t].step[i + k].time = ST_TIE;
}
static void st_clear(uint32_t t, uint32_t i)
{
    step_t *s = &trk[t].step[i % NSTEP];
    s->time = ST_REST;
    s->n = 0;
    if (i + 1u < NSTEP && trk[t].step[i + 1u].time == ST_TIE) {           /* (its tie goes too) */
        uint32_t k;
        for (k = i + 1u; k < NSTEP && trk[t].step[k].time == ST_TIE; k++)
            trk[t].step[k].time = ST_REST;
    }
}
/* the studio's styles: reggae from a pirates' island (its own, not the game's miaors). Four bars of a tune, chords and bass
 * (a minor key mostly, the sailors' chords), one of drums; the bass runs up to the first chord at the end. */
typedef struct {
    const char *name;
    uint8_t bpm, swing, chord_snd, bass_snd, dance;
    uint16_t ch, kick, snare, hat;                         /* the steps of a bar (bit 0: the first) */
    uint8_t chlen;
    int8_t bass[16];                                       /* -1 none, else semitones over the chord's root */
    uint8_t blen;                                          /* its longest note */
    uint8_t prog[4][2];                                    /* the four bars: root (0 = C), minor */
    uint8_t mel[5][2];                                     /* the tune's five notes a bar: step, length */
} st_style_t;
#define _ -1
static const st_style_t ST_STY[] = {
    {"ONE DROP", 76, 20, 1, 3, SY_GROOVE, 0x1010, 0x0100, 0x0100, 0x4444, 2,
     {0, _, _, 7, _, _, 0, _, _, _, 12, _, 7, _, _, _}, 3, {{9, 1}, {2, 1}, {9, 1}, {4, 0}},
     {{0, 2}, {3, 1}, {6, 2}, {10, 2}, {12, 3}}},
    {"ROCKERS", 84, 15, 1, 3, SY_DISCO, 0x4444, 0x0101, 0x0100, 0x5555, 1,
     {0, _, _, 0, _, _, 7, _, 0, _, _, 0, _, _, 7, _}, 2, {{9, 1}, {7, 0}, {5, 0}, {4, 0}},
     {{0, 1}, {2, 1}, {4, 2}, {8, 2}, {12, 2}}},
    {"STEPPERS", 124, 0, 1, 3, SY_TECHNO, 0x1010, 0x1111, 0x0100, 0x4444, 1,
     {0, _, 0, _, 0, _, 0, _, 0, _, 0, _, 7, _, 12, _}, 1, {{2, 1}, {0, 0}, {10, 0}, {9, 0}},
     {{0, 2}, {4, 2}, {8, 1}, {10, 1}, {12, 4}}},
    {"DUB", 70, 20, 1, 7, SY_GROOVE, 0x0010, 0x0100, 0x0100, 0x4040, 1,
     {0, _, _, _, _, _, 7, _, _, _, 0, _, _, _, _, _}, 4, {{9, 1}, {2, 1}, {9, 1}, {4, 1}},
     {{0, 4}, {6, 2}, {10, 1}, {12, 2}, {14, 2}}},
    {"SKA", 152, 0, 1, 3, SY_PUNK, 0x4444, 0x0101, 0x1010, 0x4444, 1,
     {0, _, _, _, 7, _, _, _, 12, _, _, _, 7, _, _, _}, 2, {{4, 1}, {0, 0}, {2, 0}, {11, 0}},
     {{0, 1}, {2, 1}, {4, 1}, {6, 2}, {10, 2}}},
    {"CALYPSO", 112, 10, 6, 3, SY_HIPHOP, 0x1449, 0x4141, 0x1010, 0x0404, 1,
     {0, _, _, 7, _, _, 12, _, 0, _, _, 7, _, _, 12, _}, 2, {{0, 0}, {5, 0}, {0, 0}, {7, 0}},
     {{0, 2}, {3, 2}, {6, 2}, {10, 1}, {12, 3}}},
};
#undef _
#define ST_NSTY (sizeof ST_STY / sizeof ST_STY[0])
static const int8_t ST_RUN[4] = {0, 2, 4, 5};
/* the tune: the chord's notes (0 root, 1 third, 2 fifth, 3 the octave, 4 its third), bar by bar; the last one comes home */
static const uint8_t ST_TUNE[4][5] = {{3, 2, 1, 2, 0}, {2, 3, 2, 1, 0}, {3, 4, 3, 2, 1}, {2, 1, 0, 0, 0}};             /* the bass's last beat: up to the first chord */
static void st_sound_set(uint32_t t, uint32_t v)           /* a part's sound (eng_lofi.c 5 + v), its length kept */
{
    track_t *k = &trk[t & 3u];
    int16_t len = k->p[P_SLEN], sw = k->p[P_SSWING];
    mm.st_snd[t & 3u] = (uint8_t)v;
    fm1_irq_off();
    k->eng_req = ENGI_LOFI;
    fm1_irq_on();
    apply_preset_to(k, 5u + v);
    k->p[P_SLEN] = len;
    k->p[P_SSWING] = sw;
    k->p[P_SDIV] = 2;
    k->p[P_SGATE] = 100;
    studio_level(t & 3u);
}
static void studio_theme(void)                             /* 2.8, the moon's score: the title's theme, in the studio */
{
    uint32_t t, e, i;
    for (i = 0; i < NSTEP; i++)
        st_clear(0, i), st_clear(1, i), st_clear(2, i), st_clear(3, i);
    for (t = 0; t < 4u; t++) {
        trk[t].p[P_SLEN] = TH_PART[t].nstep;
        for (e = 0; e < TH_PART[t].nev; e++) {
            const mm_ev_t *E = &TH_PART[t].ev[e];
            uint8_t ns[4] = {E->note[0], E->note[1], E->note[2], E->note[3]};
            st_set(t, E->step, ns, E->n, E->len);
        }
        trk[t].p[P_SSWING] = 0;
        st_sound_set(t, TH_PART[t].snd);
    }
    mm.st_style = (uint8_t)ST_NSTY;
    song.g[G_BPM] = MM_THEME_BPM;
}
static void studio_style(uint32_t sy)
{
    const st_style_t *S = &ST_STY[sy % ST_NSTY];
    uint32_t bar, i, k;
    if (sy == ST_NSTY) {
        studio_theme();
        return;
    }
    for (i = 0; i < NSTEP; i++)
        st_clear(0, i), st_clear(1, i), st_clear(2, i), st_clear(3, i);
    trk[0].p[P_SLEN] = trk[1].p[P_SLEN] = trk[2].p[P_SLEN] = 64;
    trk[3].p[P_SLEN] = 16;
    for (bar = 0; bar < 4u; bar++) {
        uint32_t pc = S->prog[bar][0], mi = S->prog[bar][1], o = bar * 16u;
        uint8_t ch[3], root;
        ch[0] = (uint8_t)(55u + (pc + 5u) % 12u);          /* (G3..F#4: in the keys' range) */
        ch[1] = (uint8_t)(ch[0] + (mi ? 3u : 4u));
        ch[2] = (uint8_t)(ch[0] + 7u);
        root = (uint8_t)(40u + (pc + 8u) % 12u);           /* (E2..D#3) */
        {   /* the tune: five notes, the last bar two and a long one home */
            uint8_t r = (uint8_t)(57u + (pc + 3u) % 12u), third = mi ? 3u : 4u, nt;
            const uint8_t up[5] = {0, third, 7, 12, (uint8_t)(12u + third)};
            for (i = 0; i < 5u; i++) {
                uint32_t at = S->mel[i][0], l = S->mel[i][1];
                if (bar == 3u && (i >= 2u || at >= 8u)) {
                    if (i == 4u) {
                        nt = r;
                        st_set(0, o + 8u, &nt, 1, 8);
                    }
                    continue;
                }
                nt = (uint8_t)(r + up[ST_TUNE[bar][i]]);
                st_set(0, o + at, &nt, 1, l);
            }
        }
        for (i = 0; i < 16u; i++)
            if ((S->ch >> i) & 1u)
                st_set(1, o + i, ch, 3, S->chlen);
        for (i = 0; i < 16u; i++) {
            int32_t off = S->bass[i];
            uint32_t l = 1;
            if (bar == 3u && i >= 12u)                     /* (the run) */
                off = ST_RUN[i - 12u];
            else if (bar == 3u && off >= 0)
                for (; i + l < 12u && l < S->blen && S->bass[i + l] < 0; l++) {}
            else if (off >= 0)
                for (; i + l < 16u && l < S->blen && S->bass[i + l] < 0; l++) {}
            if (off >= 0) {
                uint8_t b = (uint8_t)(root + off);
                st_set(2, o + i, &b, 1, l);
            }
        }
    }
    for (i = 0; i < 16u; i++) {
        uint8_t d = (S->kick >> i) & 1u ? 36 : (S->snare >> i) & 1u ? 62 : (S->hat >> i) & 1u ? 90 : 0;
        if (d)
            st_set(3, i, &d, 1, 1);
    }
    for (k = 1; k < 4u; k++)
        trk[k].p[P_SSWING] = S->swing;
    st_sound_set(1, S->chord_snd);
    st_sound_set(2, S->bass_snd);
    mm.st_style = (uint8_t)(sy % ST_NSTY);
    song.g[G_BPM] = S->bpm;
}
static const char *const ST_SND_NAME[13] = {"CARRE", "FIN", "FLUTE", "BASSE", "ARPEGE", "BRUIT", "CLOCHE", "BASSE P",
                                            "VOIX A", "VOIX O", "ORGUE", "CREUX", "BZZZ"};   /* (the last five: scores) */
static int st_snd_ok(int32_t v) { return v < 8 || ((mm.parts >> (v - 8)) & 1u); }
static const char *part_reward(uint32_t r)                 /* a score: a sound for the studio (the moon's: the theme) */
{
    static char b[20];
    if (r >= 5u)
        return TR("STUDIO : THEME", "STUDIO: THEME");
    str_cpy(b, TR("STUDIO : ", "STUDIO: "), sizeof b);
    str_cpy(b + str_len(b), ST_SND_NAME[8u + r], sizeof b - str_len(b));
    return b;
}
static void studio_sound(int32_t s)
{
    track_t *k = &trk[mm.st_trk & 3u];
    int32_t v = (int32_t)mm.st_snd[mm.st_trk & 3u];
    do {
        v += s > 0 ? 1 : -1;
        if (v < 0) v = 12;
        if (v > 12) v = 0;
    } while (!st_snd_ok(v));
    mm.st_snd[mm.st_trk & 3u] = (uint8_t)v;
    fm1_irq_off();
    k->eng_req = ENGI_LOFI;
    fm1_irq_on();
    {
        int16_t len = k->p[P_SLEN];
        apply_preset_to(k, 5u + (uint32_t)v);
        k->p[P_SLEN] = len;
    }
    k->p[P_SDIV] = 2;
    k->p[P_SGATE] = 100;
    studio_level(mm.st_trk & 3u);
    mm.tag = ST_SND_NAME[v];
    mm.tag_ms = fm1_ms | 1u;
}
static void studio_enter(void)
{
    uint32_t t, i;
    mel_end();
    transport_req = 2;
    mu.song = 0xFF;
    mu.tune = mu.full = 0;
    for (t = 0; t < 4u; t++)
        studio_part(t);
    mm.st_trk = 0;
    mm.st_step = 0;
    mm.st_rec = STM_JAM;
    mm.st_rec_keys = 0;
    mm.glo_state = 0;                                                        /* (a GLO window left open: closed) */
    if (project_used(mm.st_slot)) {                                          /* its steps, its sounds, its tempo */
        project_load(mm.st_slot);
    } else {
        for (t = 0; t < 4u; t++)
            for (i = 0; i < NSTEP; i++)
                trk[t].step[i].time = ST_REST, trk[t].step[i].n = 0;
        static const uint8_t ST_DEF[4] = {0, 1, 5, 4};                     /* ONE DROP ROCKERS CALYPSO SKA */
        studio_style(ST_DEF[mm.st_slot & 3u]);
    }
    song.sel = 0;
    song.g[G_SWING] = 0;
    mm_go(ST_STUDIO);
    {                                                                        /* which song: said on the way in */
        static char b1[12];
        str_cpy(b1, TR("CHANSON ", "SONG "), sizeof b1);
        b1[str_len(b1) + 1u] = 0;
        b1[str_len(b1)] = (char)('1' + mm.st_slot);
        mm.tag = b1;
        mm.tag_ms = fm1_ms | 1u;
    }
    if (MMS[26] != (uint8_t)(0xC0u | (mm.st_slot & 3u)))                    /* (kept for the next time) */
        mm_save();
}
static void studio_keys(uint32_t keys)
{
    uint32_t held = fm1_in.notes | keys, k, n = 0, i;
    uint8_t notes[4];
    track_t *t = &trk[mm.st_trk & 3u];
    for (k = 0; k < 27u && n < 4u; k++)
        if ((held >> k) & 1u)
            notes[n++] = (uint8_t)kb_map(t, k);
    if (!n)
        return;
    if (mm.st_trk != 1u && n > 1u)                                         /* (one note a step, but the chords) */
        n = 1, notes[0] = (uint8_t)kb_map(t, lowkey(keys));
    if (mm.st_rec == STM_JAM)                                                /* JOUE: they only sound */
        return;
    if (mm.st_rec == STM_REC) {                                              /* REC: where it plays (stopped: nothing) */
        if (!song.playing)
            return;
        i = t->seq_idx % st_len(mm.st_trk);
        st_set(mm.st_trk, i, notes, n, 1);
        mm.st_rec_keys = keys;                                               /* (held: it lasts, studio_tick) */
        mm.st_rec_last = (uint8_t)i;
        return;
    }
    st_set(mm.st_trk, mm.st_step, notes, n, 1);
    mm.st_end = mm.st_step;
    st_put_pending = 1;
}
#define GLO_N 20u
/* this song's chords part (A): its first chord (2 or 3 notes) becomes miaor s's chord, on the keys */
static const char *studio_take_chord(uint32_t s)
{
    const track_t *t = &trk[1];
    uint32_t i, k, len = st_len(1), m = 0, lo, a = 0, b = 0, n[4], nn = 0, o;
    for (i = 0; i < len && !m; i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n >= 2u) {
            for (k = 0; k < t->step[i].n && k < 4u; k++) n[nn++] = t->step[i].note[k];
            m = 1;
        }
    if (!m)
        return TR("PAS D'ACCORD SUR A", "NO CHORD ON A");
    for (i = 0; i < nn; i++)                                                 /* (sorted, three at most) */
        for (k = i + 1u; k < nn; k++)
            if (n[k] < n[i]) { uint32_t x = n[i]; n[i] = n[k]; n[k] = x; }
    if (nn > 3u) nn = 3u;
    o = n[0];
    while (o < 53u) o += 12u;                                                /* (into the keys: F3 .. G5) */
    while (o > 53u + 26u) o -= 12u;
    lo = o - 53u;
    a = n[1] - n[0];
    b = nn > 2u ? n[2] - n[0] : 0u;
    if (a > 15u || b > 15u || lo + (b > a ? b : a) > 26u)
        return TR("ACCORD TROP LARGE", "CHORD TOO WIDE");
    m = 1u << lo | 1u << (lo + a) | (b ? 1u << (lo + b) : 0u);
    for (i = 1; i < SY_COUNT; i++)
        if (i != s && style_chord(i) == m)
            return TR("DEJA UN AUTRE MIAOR", "ANOTHER MIAOR'S");
    MMC[2] = 'C';
    MMC[4 + 2 * s] = (uint8_t)(0x80u | lo);
    MMC[5 + 2 * s] = (uint8_t)(a | b << 4);
    return TR("NOUVEL ACCORD !", "NEW CHORD!");
}
static void studio_btn(uint32_t b)
{
    uint32_t now = fm1_ms;
    if (mm.glo_state) {                                                      /* the GLO window open */
        mm.glo_ms = now;
        if (b == B_OCTDN || b == B_OCTUP || b == B_GLO) {                    /* where: OCT- OCT+ (GLO: on) */
            mm.glo_pick = (uint8_t)((mm.glo_pick + (b == B_OCTDN ? GLO_N - 1u : 1u)) % GLO_N);
        } else if (b == B_SAVE) {                                            /* SAVE: yes */
            uint32_t r, pk = mm.glo_pick, save = 0;
            const char *msg = TR("DANS LE JEU !", "IN THE GAME!");
            if (pk <= 6u) {                                                  /* a region (or none) */
                for (r = 0; r < 6u; r++)
                    if (studio_region(r) == mm.st_slot + 1u)
                        studio_region_set(r, 0);
                if (pk) studio_region_set(pk - 1u, mm.st_slot + 1u), save = 1;
                else msg = TR("PLUS DANS LE JEU", "OUT OF THE GAME");
            } else if (pk <= 12u) {                                          /* a boss */
                studio_boss_set(pk - 7u, mm.st_slot + 1u);
                save = 1;
            } else if (pk <= 18u) {                                          /* a miaor: the chords part's first chord */
                msg = studio_take_chord(pk - 12u);
            } else {                                                         /* the miaors as they were */
                for (r = 2; r < 24u; r++) MMC[r] = 0;
                msg = TR("MIAORS D'ORIGINE", "MIAORS AS BEFORE");
            }
            mm_save();
            mm.glo_state = 0;
            mm.tag = msg;
            mm.tag_ms = now | 1u;
            if (save) {                                                      /* (the song saved too: the game reads it) */
                transport_req = 2;
                mm.st_put_save = 1;
            }
        } else {                                                             /* anything else: no */
            mm.glo_state = 0;
            mm.tag = TR("ANNULE", "CANCELLED");
            mm.tag_ms = now | 1u;
        }
        return;
    }
    switch (b) {
    case B_PLAY:
        transport_req = song.playing ? 2u : 1u;
        break;
    case B_REC:                                                              /* JOUE > PAS A PAS > REC > JOUE */
        mm.st_rec = (uint8_t)((mm.st_rec + 1u) % 3u);
        mm.st_rec_keys = 0;
        mm.tag = mm.st_rec == STM_JAM ? TR("JOUE SANS ECRIRE", "JAM: NOTHING WRITTEN") :
                 mm.st_rec == STM_STEP ? TR("PAS A PAS", "STEP BY STEP") : TR("REC EN DIRECT", "REC LIVE");
        mm.tag_ms = now | 1u;
        break;
    case B_ENV: {                                                            /* the note before, one step longer */
        uint32_t len = st_len(mm.st_trk), pv = (mm.st_step + len - 1u) % len;
        step_t *st = trk[mm.st_trk & 3u].step;
        if (mm.st_step && (st[pv].time == ST_NOTE || st[pv].time == ST_TIE)) {
            st[mm.st_step].time = ST_TIE;
            st[mm.st_step].n = 0;
            mm.st_step = (uint8_t)((mm.st_step + 1u) % len);
        } else {
            mm.tag = TR("PAS DE NOTE AVANT", "NO NOTE BEFORE");
            mm.tag_ms = now | 1u;
        }
        break;
    }
    case B_EDIT:
        st_clear(mm.st_trk, mm.st_step);
        break;
    case B_GLO: {                                                            /* this song in the game: the window */
        uint32_t r;
        mm.glo_state = 1;                                                    /* (OCT- OCT+ choose, SAVE: yes) */
        mm.glo_pick = 0;
        for (r = 0; r < 6u; r++)
            if (studio_region(r) == mm.st_slot + 1u)
                mm.glo_pick = (uint8_t)(r + 1u);
        mm.glo_ms = now;
        break;
    }
    case B_SEQ: {                                                            /* the part's length: 16 32 48 64 16 */
        static char lb[16];
        track_t *k = &trk[mm.st_trk & 3u];
        uint32_t len = st_len(mm.st_trk), nl = len >= 64u ? 16u : len + 16u, i, empty = 1;
        if (nl > len) {                                                      /* a new page: the last one again, */
            for (i = len; i < nl; i++)                                       /* if it was empty */
                if (k->step[i].time == ST_NOTE)
                    empty = 0;
            if (empty)
                for (i = len; i < nl; i++)
                    k->step[i] = k->step[i - 16u];
        }
        k->p[P_SLEN] = (int16_t)nl;
        if (mm.st_step >= nl)
            mm.st_step = (uint8_t)(mm.st_step % 16u);
        str_cpy(lb, TR("PAS ", "STEPS "), sizeof lb);
        fmt_int(lb + str_len(lb), (int32_t)nl);
        mm.tag = lb;
        mm.tag_ms = now | 1u;
        break;
    }
    case B_SCL:
        if (mm.st_clear_ms && now - mm.st_clear_ms < 1500u) {
            uint32_t i;
            for (i = 0; i < NSTEP; i++)
                st_clear(mm.st_trk, i);
            mm.st_clear_ms = 0;
            mm.tag = TR("EFFACE", "CLEARED");
        } else {
            mm.st_clear_ms = now | 1u;
            mm.tag = TR("ENCORE: EFFACER", "AGAIN: CLEAR");
        }
        mm.tag_ms = now | 1u;
        break;
    case B_SAVE:
        transport_req = 2;
        mm.st_rec_keys = 0;
        mm.st_clear_ms = 0;
        mm.st_put_save = 1;                                                  /* (saved once it has stopped) */
        break;
    case B_ARP:                                                              /* the next song */
        transport_req = 2;
        mm.st_slot = (uint8_t)((mm.st_slot + 1u) & 3u);
        studio_enter();
        {
            static char b2[12];
            str_cpy(b2, TR("CHANSON ", "SONG "), sizeof b2);
            b2[str_len(b2) + 1u] = 0;
            b2[str_len(b2)] = (char)('1' + mm.st_slot);
            mm.tag = b2;
            mm.tag_ms = now | 1u;
        }
        break;
    default:
        break;
    }
}
static void studio_knob(uint32_t axis, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1;
    if (axis == 1u && st_put_pending && fm1_in.notes && mm.st_rec == STM_STEP) {   /* a note held: K1 its length */
        step_t *st = trk[mm.st_trk & 3u].step;
        if (d > 0 && mm.st_end + 1u < st_len(mm.st_trk)) {
            mm.st_end++;
            st[mm.st_end].time = ST_TIE;
            st[mm.st_end].n = 0;
        } else if (d < 0 && mm.st_end > mm.st_step) {
            st[mm.st_end].time = ST_REST;
            mm.st_end--;
        }
    } else if (axis == 1u)
        mm.st_step = (uint8_t)((mm.st_step + st_len(mm.st_trk) + d) % st_len(mm.st_trk));
    else if (axis == 2u) {
        mm.st_trk = (uint8_t)clamp((int32_t)mm.st_trk - d, 0, 3);           /* (clockwise: up) */
        if (mm.st_step >= st_len(mm.st_trk))
            mm.st_step = (uint8_t)(mm.st_step % 16u);
    } else if (axis == 3u)
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + d, 40, 240);
    else {
        int32_t ns = (int32_t)ST_NSTY + (((mm.parts >> 5) & 1u) ? 1 : 0);   /* (+ the theme, its score found) */
        int32_t v = ((int32_t)mm.st_style + d + ns) % ns;
        studio_style((uint32_t)v);
        mm.tag = mm.st_style == ST_NSTY ? TR("THEME", "THEME") : ST_STY[mm.st_style].name;
        mm.tag_ms = fm1_ms | 1u;
    }
    song.sel = mm.st_trk;
}
static void studio_tick(void)
{
    if (mm.glo_state && fm1_ms - mm.glo_ms > 8000u) {                        /* (no answer: no) */
        mm.glo_state = 0;
        mm.tag = TR("ANNULE", "CANCELLED");
        mm.tag_ms = fm1_ms | 1u;
    }
    if (st_put_pending && !fm1_in.notes) {                                   /* the keys up: the next step */
        st_put_pending = 0;
        mm.st_step = (uint8_t)((mm.st_end + 1u) % st_len(mm.st_trk));
    }
    if (mm.st_rec_keys) {                                                    /* REC: a note held lasts */
        uint32_t len = st_len(mm.st_trk), cur;
        step_t *st = trk[mm.st_trk & 3u].step;
        if (mm.st_rec != STM_REC || !song.playing || !(fm1_in.notes & mm.st_rec_keys)) {
            mm.st_rec_keys = 0;
        } else if ((cur = trk[mm.st_trk & 3u].seq_idx % len) != mm.st_rec_last) {
            if (cur != (mm.st_rec_last + 1u) % len || cur == 0u) {           /* (a jump, the loop's start: it ends) */
                mm.st_rec_keys = 0;
            } else {
                st[cur].time = ST_TIE;
                st[cur].n = 0;
                mm.st_rec_last = (uint8_t)cur;
            }
        }
    }
    if (mm.st_put_save && !song.playing && transport_req != 1u) {
        uint32_t out = mm.st_put_save == 2u;
        mm.st_put_save = 0;
        mm.tag = project_save(mm.st_slot) == 0 ? TR("CHANSON GARDEE", "SONG SAVED") : TR("PAS GARDEE", "NOT SAVED");
        mm.tag_ms = fm1_ms | 1u;
        if (out) {
            mm_title();
            return;
        }
    }
    if (song.playing)
        mm.dirty = 1;
}
static uint32_t studio_lit(void)                                             /* the keys of the step under the cursor */
{
    const step_t *s = &trk[mm.st_trk & 3u].step[mm.st_step];
    uint32_t lit = 0, k, i;
    if (s->time != ST_NOTE || mm.st_rec != STM_STEP)
        return 0;
    for (i = 0; i < s->n; i++)
        for (k = 0; k < 27u; k++)
            if (kb_map(&trk[mm.st_trk & 3u], k) == s->note[i])
                lit |= 1u << k;
    return lit;
}

static void m1_input(void)
{
    uint32_t released = 0, pressed = fm1_input_edges(&released), k, keys;
    int32_t s;
    master_poll();
    midi_take();
    mv_tick();
    s = panel_enc(EN_PRESET);
    if (s && mm.st == ST_STUDIO) {
        studio_sound(s);
        s = 0;
    }
    if (s) {
        mm_sound((uint32_t)clamp((int32_t)mm.pad + (s > 0 ? 1 : -1), 0, (int32_t)MM_NSND - 1));
        mm.tag = MM_SND_NAME[mm.pad];
        mm.tag_ms = fm1_ms | 1u;
        mm.active_ms = fm1_ms;
        mm_save();
    }
    {
        static const uint8_t EN[5] = {EN_SELECT, EN_K1, EN_ALGO, EN_K2, EN_K3};
        static const uint8_t AXIS[5] = {1, 1, 2, 2, 3};
        for (k = 0; k < 5u; k++) {
            s = panel_enc(EN[k]);
            if (s) {
                mm_knob(AXIS[k], s);
                mm.active_ms = fm1_ms;
            }
        }
        s = panel_enc(EN_K4);
        if (s) {
            mm.active_ms = fm1_ms;
            if (mm.st == ST_STUDIO) {
                mm_knob(4, s);
            } else if (mm.st == ST_TITLE || mm.st == ST_OPT) {
                mm_knob(2, s);
            } else if (mm.st == ST_PLAY && mm.ms == MMS_OFF && !mm.dance && !mm.slide && !mm.battle) {   /* K4 */
                uint32_t n = mm_nstyle();
                mm.lis_ms = fm1_ms | 1u;
                if (n) {
                    int32_t v = (int32_t)(mm.lis ? mm.lis : mm.lis_last);
                    v += s > 0 ? 1 : -1;
                    if (v < 1) v = (int32_t)n;
                    if (v > (int32_t)n) v = 1;
                    mm.lis = (uint8_t)v;
                    {                                                        /* 2.7.5: its chord heard and lit, */
                        uint32_t c = style_chord((uint32_t)v);              /* not cast (the keys cast it) */
                        mv_start(&c, 1, 700, 0, 0xFFFFu);
                    }
                } else {
                    mm.lis = 0;
                    mm.tag = TR("PAS DE STYLE", "NO STYLE YET");
                    mm.tag_ms = fm1_ms | 1u;
                }
            }
        }
    }
    for (k = 0; k < FM1_NBTN; k++) {
        if ((pressed >> k) & 1u)
            mm_btn(panel_btn_of(k), 1), mm.active_ms = fm1_ms;
        if ((released >> k) & 1u)
            mm_btn(panel_btn_of(k), 0);
    }
    keys = fm1_input_note_edges();
    if (keys) {
        mm.active_ms = fm1_ms;
        mm_keys(keys);
    }
    if (mm.home_down && fm1_ms - mm.home_ms >= 1200u) {
        mm.home_down = 0;
        if (mm.st == ST_PLAY && !mm.slide && mm.unsaved)
            game_save_now();
        if (mm.st == ST_STUDIO) {                                            /* the song kept, then the title */
            transport_req = 2;
            mm.st_rec_keys = 0;
            mm.st_put_save = 2;
        } else {
            mm_title();
        }
    }
    while ((int32_t)(fm1_ms - mm.tick_ms) >= (int32_t)MM_TICK) {
        mm.tick_ms += MM_TICK;
        mm_tick();
        mm.dirty = 1;
        if ((int32_t)(fm1_ms - mm.tick_ms) > 500)
            mm.tick_ms = fm1_ms;
    }
}

static void panel_led(uint32_t label, int on) { fm1_led_key(panel.btn[label], on); }

static void m1_leds(void)
{
    uint32_t k, lit = fm1_in.notes | mv.lit | mel_help() | (mm.st == ST_STUDIO ? studio_lit() : 0u);
    if (mm.st == ST_TITLE && ((fm1_ms / 400u) % 4u) == 0u)
        lit |= 1u << 7;
    for (k = 0; k < 27u; k++)
        fm1_led_key(14u + k, (int)((lit >> k) & 1u));
    panel_led(B_SEQ, mm.st == ST_BOOK);
    panel_led(B_ENV, mm.st == ST_OPT || (mm.st == ST_TITLE && ((fm1_ms / 800u) & 1u)));
    panel_led(B_PLAY, mm.st == ST_TITLE || mm.ms == MMS_LISTEN || (mm.st == ST_BOOK && mm.ms == MMS_OFF) ||
                      (mm.st == ST_STUDIO && song.playing));
    panel_led(B_REC, mm.st == ST_STUDIO && (mm.st_rec == STM_STEP || (mm.st_rec == STM_REC && (fm1_ms / 250u) & 1u)));
    panel_led(B_HOME, mm.home_down);
    panel_led(B_SAVE, mm.tag_ms && fm1_ms - mm.tag_ms < 1300u && mm.tag && mm.tag[0] == 'S');
    panel_led(B_OCTDN, 0);
    panel_led(B_OCTUP, 0);
}
