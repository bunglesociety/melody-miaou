/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Alexis Arakis (Bungle Society) */
/* Melody Miaou 2.0 on the FM-1: the screen. An 80 x 80 grid (3 x 3 px each on the 240 x 240 panel) in
 * four greens, drawn whole every step of the game (33 ms); only the rows that changed go to the LCD.
 * The island: 10 x 10 tiles of 8 x 8 (mm_isle.h, tools/mm_isle.py), the region's floor and walls, the birds on their
 * fences, the lines the styles open, the wrong notes, the boss; the cat (mm_sprites.h, chosen with Theo). The pictures
 * of the old palette (the cat, the birds, the icons, the words) come down to the four greens at the end of each frame.
 * Over a bird that sings, two bubbles say what to do without a word: the bird's notes (dots, high or low as they
 * sound), then the cat's: empty rings, one a note to play, filled as they are played. */

static uint16_t mm_fb[80u * 80u] __attribute__((section(".pool")));
static uint32_t mm_rowsig[80];
static uint8_t mm_full = 1;

#define MRGB(r, g, b) ((uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))
static uint16_t p565(uint32_t c)
{
    return (uint16_t)(((c >> 19) & 31u) << 11 | ((c >> 10) & 63u) << 5 | ((c >> 3) & 31u));
}
/* the four greens, light to dark */
static const uint32_t GB_RGB[4] = {MRGB(224, 248, 208), MRGB(136, 192, 112), MRGB(52, 104, 86), MRGB(8, 24, 32)};
static uint16_t GB[4];

/* ------------------------------------------------------------ drawing */
static void fpc(int32_t x, int32_t y, uint32_t v)
{
    if ((uint32_t)x < 80u && (uint32_t)y < 80u)
        mm_fb[(uint32_t)y * 80u + (uint32_t)x] = (uint16_t)v;
}
static void draw_style_fx(void);
static void draw_vs(void);
static void fsh(int32_t x, int32_t y, uint32_t s) { fpc(x, y, GB[s & 3u]); }    /* a shade */
static void fp(int32_t x, int32_t y, uint32_t c)                             /* a colour of the old pictures' palette */
{
    if (c && c < MM_NPAL)
        fpc(x, y, MM_PAL[c]);
}
static void frect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t s)
{
    int32_t i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            fsh(i, j, s);
}
static uint32_t hsh(int32_t x, int32_t y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static void fspr(uint32_t id, int32_t x, int32_t y, uint32_t flip)            /* an old picture */
{
    const mm_spr_t *s = &MM_SPR[id];
    int32_t i, j;
    for (j = 0; j < s->h; j++)
        for (i = 0; i < s->w; i++)
            fp(x + i, y + j, s->px[j * s->w + (flip ? s->w - 1 - i : i)]);
}
static void fspr_halo(uint32_t id, int32_t x, int32_t y, uint32_t flip, uint32_t sh)   /* its outline, around it */
{
    const mm_spr_t *s = &MM_SPR[id];
    int32_t i, j, k;
    static const int8_t O[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (j = 0; j < s->h; j++)
        for (i = 0; i < s->w; i++)
            if (s->px[j * s->w + (flip ? s->w - 1 - i : i)])
                for (k = 0; k < 4; k++)
                    fsh(x + i + O[k][0], y + j + O[k][1], sh);
}
static void mspr(uint32_t id, int32_t x, int32_t y, uint32_t flip, int inv)   /* a picture in shades (mm_isle.h) */
{
    const is_spr_t *s = &IS_SPR[id];
    int32_t i, j;
    for (j = 0; j < s->h; j++)
        for (i = 0; i < s->w; i++) {
            uint32_t v = s->px[j * s->w + (flip ? s->w - 1 - i : i)];
            if (v < 4u)
                fsh(x + i, y + j, inv ? 3u - v : v);
        }
}
static void mtile(uint32_t id, int32_t x, int32_t y, int clear0)            /* a tile; clear0: its 0 see-through */
{
    int32_t i, j;
    for (j = 0; j < 8; j++) {
        uint32_t r = IS_TILE[id][j];
        for (i = 0; i < 8; i++) {
            uint32_t v = (r >> (14 - 2 * i)) & 3u;
            if (!(clear0 && !v))
                fsh(x + i, y + j, v);
        }
    }
}
static int32_t ftext_w(const char *s, int32_t sc)
{
    int32_t w = 0;
    for (; *s; s++)
        w += sc * PF_ADV[((uint8_t)*s - 32u) < 95u ? (uint8_t)*s - 32u : 0u];
    return w;
}
static void ftext(int32_t x, int32_t y, const char *s, uint32_t sh, int32_t sc)   /* in a shade */
{
    for (; *s; s++) {
        uint32_t g = (uint8_t)*s - 32u;
        int32_t r, k;
        if (g >= 95u)
            g = 0;
        for (r = 0; r < 5 * sc; r++) {
            uint32_t b = PF_ROWS[g][r / sc];
            for (k = 0; k < 8 * sc; k++)
                if (b & (0x80u >> (k / sc)))
                    fsh(x + k, y + r, sh);
        }
        x += sc * PF_ADV[g];
    }
}
static void ftext_c(int32_t y, const char *s, uint32_t sh, int32_t sc) { ftext(40 - ftext_w(s, sc) / 2, y, s, sh, sc); }
static void ftext_sh(int32_t y, const char *s, int32_t sc)                   /* light, a dark shadow */
{
    int32_t x = 40 - ftext_w(s, sc) / 2;
    ftext(x + 1, y + 1, s, 3, sc);
    ftext(x, y, s, 0, sc);
}
static void box(int32_t x0, int32_t y0, int32_t w, int32_t h)               /* a window: light, a dark frame */
{
    int32_t x, y;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            fsh(x, y, (x == x0 || y == y0 || x == x0 + w - 1 || y == y0 + h - 1) ? 3u :
                      (x == x0 + 1 || y == y0 + 1 || x == x0 + w - 2 || y == y0 + h - 2) ? 1u : 0u);
}
static void paper(void)
{
    box(0, 0, 80, 80);
}

/* every pixel to the nearest of the four greens (the old pictures, the words) */
static void gb_quantize(void)
{
    uint32_t i;
    for (i = 0; i < 6400u; i++) {
        uint32_t v = mm_fb[i], r, g, b, l;
        if (v == GB[0] || v == GB[1] || v == GB[2] || v == GB[3])
            continue;
        r = (v >> 11) & 31u;
        g = (v >> 5) & 63u;
        b = v & 31u;
        l = r * 2u * 77u + g * 150u + b * 2u * 29u;                           /* (0 .. 31 * 2 * 256) */
        mm_fb[i] = GB[l > 11000u ? 0 : l > 6200u ? 1 : l > 2600u ? 2 : 3];
    }
}

/* ------------------------------------------------------------ the island */
/* a style's look on the cat (x, y: his picture's top-left, seen from the front) */
static void style_clothes(uint32_t s, int32_t x, int32_t y)
{
    switch (s) {
    case SY_GROOVE: mspr(IS_HAT, x - 1, y - 2, 0, 0); break;
    case SY_ROCK: mspr(IS_GUITAR, x + 6, y + 2, 0, 0); break;
    case SY_PUNK: mspr(IS_MOHAWK, x + 2, y - 1, 0, 0); break;
    case SY_DISCO:
        mspr(IS_SHADES, x + 1, y + 3, 0, 0);
        mspr(IS_BALL, x + 2, y - 9, (mm.tick / 4u) & 1u, 0);
        break;
    case SY_TECHNO: mspr(IS_PHONES, x - 1, y - 1, 0, 0); break;
    case SY_HIPHOP:
        mspr(IS_CAP, x, y - 1, (mm.tick / 6u) & 1u, 0);
        mspr(IS_CHAIN, x + 1, y + 6, 0, 0);
        break;
    default: break;
    }
}
/* its dance: where the cat goes, his picture (flip: bit 8) */
static uint32_t style_dance(uint32_t s, int32_t *dx, int32_t *dy)
{
    uint32_t t = mm.tick, id = MSP_MINI_FRONT, fl = 0;
    *dx = *dy = 0;
    switch (s) {
    case SY_GROOVE: *dx = ((t / 8u) & 1u) ? 1 : -1; break;
    case SY_ROCK: *dy = ((t / 6u) & 1u) ? -2 : 0; id = ((t / 6u) & 1u) ? MSP_MINI_HAPPY : id; break;
    case SY_PUNK: *dy = ((t / 4u) & 1u) ? -2 : 0; fl = (t / 8u) & 1u; break;
    case SY_DISCO: id = ((t / 8u) & 1u) ? MSP_MINI_HAPPY : id; *dy = -(int32_t)((t / 8u) & 1u); break;
    case SY_TECHNO: *dy = (int32_t)((t / 3u) & 1u); break;
    case SY_HIPHOP: fl = (t / 3u) & 1u; *dx = ((t / 6u) & 1u) ? 1 : 0; break;
    default: break;
    }
    return id | fl << 8;
}
static int lock_open_in(uint32_t n, int32_t x, int32_t y)
{
    uint32_t i;
    for (i = 0; i < IS_ROOM[n].nlock; i++)
        if (IS_ROOM[n].lock[3u * i] == x && IS_ROOM[n].lock[3u * i + 1u] == y)
            return lock_open(n, i);
    return 1;
}
/* screen n's tiles at ox, oy (the birds on them too) */
static void draw_room(uint32_t n, int32_t ox, int32_t oy)
{
    const is_room_t *R = &IS_ROOM[n];
    const uint8_t *st = IS_STYLE[R->region % IS_NREGION];
    int32_t x, y;
    int clear_wall = st[2] != MT_CRATE && st[2] != MT_HOUSE;
    for (y = 0; y < 10; y++)
        for (x = 0; x < 10; x++) {
            uint32_t t = R->t[y * 10 + x], fl = (hsh(x + (int32_t)n * 13, y) % 5u) ? st[0] : st[1];
            int32_t px = ox + x * IS_T, py = oy + y * IS_T;
            if (px <= -8 || px >= 80 || py <= -8 || py >= 80)
                continue;
            switch (t) {
            case TI_WALL:
                if (clear_wall)
                    mtile(fl, px, py, 0);
                mtile(st[2], px, py, clear_wall);
                break;
            case TI_BLOCK:
                mtile(fl, px, py, 0);
                mtile(st[3], px, py, 1);
                break;
            case TI_WATER:
                mtile(((mm.beat >> 1) & 1u) ? MT_WATER2 : MT_WATER, px, py, 0);
                break;
            case TI_FLOWER:
                mtile(fl, px, py, 0);
                mtile(MT_FLOWER, px + ((mm.beat & 1u) ? 0 : 1) - 1 + 1, py, 1);   /* (they sway on the beat) */
                break;
            case TI_LOCK:
                mtile(fl, px, py, 0);
                if (!lock_open_in(n, x, y)) {
                    int sing = mm.ms == MMS_SING && mv.phase == 1u && mv.busy && n == rm.n && mm.door >= 0 &&
                               R->lock[3u * (uint32_t)mm.door] == x && R->lock[3u * (uint32_t)mm.door + 1u] == y;
                    mspr(IS_FENCE, px, py, 0, 0);
                    fspr(sing ? MSP_BIRD_SING : MSP_BIRD, px, py - 3 - (sing ? 1 : 0), 0);
                }
                break;
            case TI_OBST: {
                const uint8_t *ob = IS_OBST_T[R->obst % 6u];
                int cross = x == R->ox && y == R->oy;
                if (cross && obst_open(n)) {
                    mtile(ob[1], px, py, 0);
                } else {
                    mtile(ob[0], px, py, 0);
                    if (cross) {                                             /* its crossing: two posts */
                        int32_t k;
                        for (k = 0; k < 3; k++) {
                            fsh(px, py + 2 + k, 0);
                            fsh(px + 7, py + 2 + k, 0);
                        }
                        fsh(px, py + 1, 3);
                        fsh(px + 7, py + 1, 3);
                    }
                }
                break;
            }
            case TI_BGATE:
                mtile(fl, px, py, 0);
                if (!boss_beaten(n))
                    mspr(IS_BGATE, px, py, 0, 0);
                break;
            default:                                                         /* floor, a door, under the boss */
                mtile(fl, px, py, 0);
                break;
            }
        }
}
static void draw_enemies(void)
{
    uint32_t i;
    for (i = 0; i < rm.nen; i++) {
        int32_t hop = (int32_t)(fm1_ms - (mm.beat_ms - mu_beat_len())) < 120 ? 1 : 0;
        if (mm.style_t) {                                                    /* a style: they dance too */
            uint32_t q = (fm1_ms / 180u + i) & 3u;
            mspr(q & 1u ? IS_ENEMY1 : IS_ENEMY0, rm.en[i].x * IS_T + (q == 1u ? 1 : q == 3u ? -1 : 0),
                 rm.en[i].y * IS_T - (q & 1u ? 2 : 0), q >= 2u, 0);
            continue;
        }
        mspr((mm.beat + i) & 1u ? IS_ENEMY1 : IS_ENEMY0, rm.en[i].x * IS_T, rm.en[i].y * IS_T - hop, rm.en[i].dir < 0, 0);
    }
}
static void cat_px(int32_t *x, int32_t *y)
{
    *x = mm.cx * IS_T + (mm.prog ? mm.mdx * (int32_t)mm.prog : 0);
    *y = mm.cy * IS_T + (mm.prog ? mm.mdy * (int32_t)mm.prog : 0);
}
static void draw_cat(int32_t ox, int32_t oy)
{
    int32_t x, y;
    uint32_t id = MSP_MINI_FRONT, fl = 0;
    if (mm.hurt && ((mm.hurt / 2u) & 1u))
        return;
    cat_px(&x, &y);
    x += ox;
    y += oy;
    if (mm.style_t && !mm.prog) {                                            /* a style: its clothes, its dance */
        int32_t dx, dy;
        uint32_t v = style_dance(mm.style, &dx, &dy);
        id = v & 255u;
        fl = v >> 8;
        x += dx + 4 - MM_SPR[id].w / 2;
        y += dy + 8 - MM_SPR[id].h;
        if (rm.R->region >= 4u)
            fspr_halo(id, x, y, fl, 1);
        fspr(id, x, y, fl);
        style_clothes(mm.style, x, y);
        return;
    }
    if (mm.st == ST_PLAY && !mm.dance && !mm.prog && !mm.battle && mm.ms == MMS_OFF &&
        fm1_ms - mm.active_ms > 5000u) {                                     /* left alone: he dances on the spot */
        int32_t dx, dy;
        uint32_t v = style_dance(SY_GROOVE, &dx, &dy);
        fspr(v & 255u, x + dx + 4 - MM_SPR[v & 255u].w / 2, y + dy + 8 - MM_SPR[v & 255u].h, v >> 8);
        return;
    }
    if (mm.dance)
        id = ((mm.dance / 4u) & 1u) ? MSP_MINI_HAPPY : MSP_MINI_FRONT, y -= (int32_t)((mm.dance / 4u) & 1u);
    else if (mm.face == 2u)
        id = mm.prog && mm.step ? MSP_MINI_BACK1 : MSP_MINI_BACK0;
    else if (mm.face == 0u || mm.face == 1u)
        id = mm.prog && mm.step ? MSP_MINI_SIDE1 : MSP_MINI_SIDE0, fl = mm.face == 0u;
    if (mm.bump && (mm.face == 0u || mm.face == 1u))
        x += mm.face ? 1 : -1;
    x += 4 - MM_SPR[id].w / 2;
    y += 8 - MM_SPR[id].h;
    if (rm.R->region >= 4u)
        fspr_halo(id, x, y, fl, 1);                                          /* (at night: a light outline) */
    fspr(id, x, y, fl);
}
static void draw_boss(void)
{
    int32_t x = 4 * IS_T, y = 3 * IS_T, k, n;
    uint32_t t = mm.tick, r = rm.R->region % IS_NREGION, fr, sing;
    if (!rm.R->boss)
        return;
    if (boss_beaten(rm.n)) {                                                 /* beaten: it spins away */
        int32_t f = (int32_t)(fm1_ms - mm.t0) / 40;
        if (mm.st != ST_DONE || f > 40)
            return;
        mspr(IS_BOSSK0A + r * 2u + ((t / 3u) & 1u), x + f / 3, y - f, (t / 2u) & 1u, (t / 3u) & 1u);
        return;
    }
    sing = mm.ms == MMS_SING && mm.door == DOOR_BOSS;
    fr = sing ? (t / 4u) & 1u : (t / 30u) & 1u;
    if (sing) {                                                              /* each its own dance */
        switch (r) {
        case 0: x += fr ? 3 : -3; break;                                     /* the crab: sideways */
        case 1: y -= fr ? 3 : 0; break;                                      /* the gull: flaps up */
        case 2: y -= ((t / 6u) & 1u) ? 4 : 0; break;                         /* the yeti: jumps */
        case 3: x += (int32_t)((t / 4u) % 4u) - 2; break;                    /* the caterpillar: crawls */
        case 4: x += fr ? 1 : -1; break;                                     /* the owl: turns its head */
        default: y += ((t / 5u) % 4u == 1u) ? -2 : ((t / 5u) % 4u == 3u) ? 2 : 0; break;   /* the king: floats */
        }
    } else if (mm.boss_laugh) {
        x += (mm.boss_laugh & 2u) ? 1 : -1;
    } else {
        y += (mm.beat & 1u) ? -1 : 0;
    }
    mspr(IS_BOSSK0A + r * 2u + fr, x, y, 0, mm.boss_hit && ((mm.boss_hit / 2u) & 1u));
    if (mm.boss_laugh)
        ftext(x + 17, y - 1, "HA", 3, 1);
    for (k = 0; k < (int32_t)mm.nmin; k++)                                   /* its minions */
        mspr(((t / 6u) & 1u) ? IS_ENEMY1 : IS_ENEMY0, mm.minx[k] / 16 - 4, mm.miny[k] / 16 - 4, (t / 12u) & 1u, 0);
    n = IS_BOSS_N[r];                                                        /* the phrases danced back: stars */
    box(40 - n * 3 - 3, 0, n * 6 + 5, 9);
    for (k = 0; k < n; k++)
        mspr(k < (int32_t)mm.ph ? IS_STAR : IS_STAR0, 40 - n * 3 + k * 6, 1, 0, 0);
}

/* the two bubbles: the bird's notes (dots, high or low), the cat's to play (rings, filled as played) */
static void draw_bubbles(void)
{
    int32_t cx, cy, y0, i, x, step, n;
    uint32_t icon;
    if (mm.dodge_ms || !mm.bubbles)                                          /* (2.6.1: off, the keys' lights tell) */
        return;
    if (mm.ms == MMS_OFF || mm.door == DOOR_BOOK || (mm.door < 0 && mm.door != DOOR_BOSS && mm.door != DOOR_FINISH &&
                                                     mm.st != ST_TEACH))
        return;
    cat_px(&cx, &cy);
    y0 = (mm.st == ST_TEACH || mm.door == DOOR_BOSS || mm.door == DOOR_FINISH) ? 56 : cy >= 40 ? 0 : 56;
    box(0, y0, 80, 24);
    /* the bird's row */
    icon = mm.door == DOOR_BOSS ? MSP_NOTE : MSP_BIRD;
    (void)icon;
    if (mm.door == DOOR_BOSS || mm.door == DOOR_FINISH)
        mspr(IS_ENEMY0, 2, y0 + 3, 0, 0);
    else
        fspr(MSP_BIRD, 2, y0 + 3, 0);
    if (mm.door == DOOR_FINISH || mm.door == DOOR_TEACH)                     /* a style: its name */
        ftext(36, y0 + 4, STYLE_NAME[(rm.R->region + 1u) % SY_COUNT], 3, 1);
    n = mm.nsing;
    step = n > 12 ? 4 : 5;
    for (i = 0; i < n; i++) {
        uint32_t m = mm.sing[i], c, k;
        int shown = mm.ms != MMS_SING || i < (int32_t)mm.sung;
        int32_t yy;
        x = 12 + i * step;
        if (!m || !shown)
            continue;
        k = lowkey(m);
        yy = y0 + 3 + (mm.kind == GK_O ? 3 : (int32_t)(24u - (k > 24u ? 24u : k)) / 4);
        for (c = 0; c < bits(m) && c < 3u; c++)
            mspr(IS_DOT, x, yy - (int32_t)c * 3, 0, mm.ms == MMS_SING && i == (int32_t)mm.sung - 1);
    }
    /* the cat's row: what to play */
    fspr(MSP_MINI_FRONT, 1, y0 + 13, 0);
    x = 14;
    for (i = 0; i < (int32_t)mm.nplay; i++) {
        uint32_t c, nc = bits(mm.play[i]);
        int done = mm.ms == MMS_OPEN || mm.ms == MMS_DANCE || (mm.ms == MMS_LISTEN && i < (int32_t)mm.pos);
        int next = mm.ms == MMS_LISTEN && i == (int32_t)mm.pos;
        int32_t sx = x + (mm.shake ? ((mm.shake & 1u) ? 1 : -1) : 0);
        int32_t sy = y0 + 15 - ((next && ((fm1_ms / 250u) & 1u)) ? 1 : 0) - (nc > 1u ? 2 : 0);
        for (c = 0; c < nc && c < 3u; c++)
            mspr(done ? IS_RINGLIT : IS_RING, sx, sy - (int32_t)c * 3 + (nc > 2u ? 2 : 0), 0, 0);
        x += 7;
    }
}
static void draw_hint(void)                                                  /* a thought: the style this line wants */
{
    int32_t x, y, w, h, i, j;
    const char *nm;
    if (!mm.hint_t || !((mm.hint_t / 8u) % 4u))
        return;
    cat_px(&x, &y);
    nm = mm_known(mm.hint) ? STYLE_NAME[mm.hint % SY_COUNT] : "?";
    w = ftext_w(nm, 1) + 5;
    h = 10;
    x += 4;
    y -= 3;
    if (x - w / 2 < 0) x = w / 2;
    if (x + w / 2 > 79) x = 79 - w / 2;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (!((i == 0 || i == w - 1) && (j == 0 || j == h - 1)))
                fsh(x - w / 2 + i, y - h + j, (i == 0 || j == 0 || i == w - 1 || j == h - 1) ? 3u : 0u);
    fsh(x - 1, y + 1, 3);
    ftext(x - w / 2 + 3, y - h + 3, nm, 3, 1);
}
static void draw_flown(void)
{
    int32_t f = mm.flown;
    if (!mm.flown)
        return;
    fspr((f / 3) & 1 ? MSP_FLY1 : MSP_FLY0, mm.flown_x * IS_T + f, mm.flown_y * IS_T - 4 - f * 2, 0);
}
static void draw_cast(void)                                                  /* a style: notes fly, its name */
{
    uint32_t k;
    int32_t x, y;
    if (!mm.style_t || mm.st != ST_PLAY)
        return;
    cat_px(&x, &y);
    for (k = 0; k < 6u; k++) {
        uint32_t h = hsh((int32_t)k, (int32_t)mm.style_t / 6);
        fspr(MSP_NOTE, x - 6 + (int32_t)(h % 20u), y - 12 + (int32_t)((h >> 8) % 10u), 0);
    }
    /* (2.6.1: no name on the screen, the show says it) */
}
/* 2.8: a hidden score: a little sheet, a staff and a note, twinkling in its corner */
static void draw_part(void)
{
    uint32_t r = rm.R->region % 6u, t = fm1_ms / 120u;
    int32_t x, y;
    if (((mm.parts >> r) & 1u) || MM_PART[r][0] != rm.n)
        return;
    x = MM_PART[r][1] * IS_T;
    y = MM_PART[r][2] * IS_T - (int32_t)((fm1_ms / 300u) & 1u);              /* (it bobs) */
    frect(x, y, 8, 8, 3);                                                    /* (a dark frame: it stands out) */
    frect(x + 1, y + 1, 6, 6, 0);
    frect(x + 1, y + 2, 6, 1, 2); frect(x + 1, y + 4, 6, 1, 2); frect(x + 1, y + 6, 6, 1, 2);
    frect(x + 3, y + 4, 2, 2, 3); frect(x + 4, y + 1, 1, 4, 3); frect(x + 5, y + 1, 1, 1, 3);
    frect(x + (int32_t)(t % 4u < 2u ? 0 : 7), y + (int32_t)(t % 2u ? 0 : 7), 1, 1, (t & 1u) ? 3u : 0u);   /* (twinkle) */
}
static void draw_part_found(void)                          /* picked up: sparkles round the cat */
{
    uint32_t t, k;
    int32_t cx, cy;
    if (!mm.part_ms || mm.st != ST_PLAY)
        return;
    t = fm1_ms - mm.part_ms;
    cat_px(&cx, &cy);
    for (k = 0; k < 8u; k++) {
        static const int8_t D[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
        int32_t r = 3 + (int32_t)(t / 60u) % 9;
        frect(cx + 4 + D[k][0] * r, cy + 3 + D[k][1] * r, 1, 1, ((k + t / 100u) & 1u) ? 3u : 0u);
    }
}
static void draw_world(void)
{
    if (mm.slide) {                                                          /* the next screen slides in */
        int32_t p = (int32_t)(SLIDE_T - mm.slide) * 80 / (int32_t)SLIDE_T, s = mm.slide_side;
        int32_t dx = s == 1 ? -1 : s == 0 ? 1 : 0, dy = s == 3 ? -1 : s == 2 ? 1 : 0;
        draw_room(mm.slide_from, dx * p, dy * p);
        draw_room(rm.n, dx * p - dx * 80, dy * p - dy * 80);
        draw_cat(dx * p - dx * 80, dy * p - dy * 80);
        return;
    }
    draw_room(rm.n, 0, 0);
    draw_part();
    draw_boss();
    draw_enemies();
    draw_cat(0, 0);
    draw_part_found();
    draw_style_fx();
    draw_flown();
    draw_cast();
    draw_hint();
    draw_bubbles();
}

/* ------------------------------------------------------------ the pages */
/* switched on: the kitsch show. Rings rush out of the middle, the landscape rises tile row by tile row, the letters
 * drop (MELODY) and fly in (MIAOU) one per fanfare note, a flash, and the cat lands in a burst of stars */
static void draw_mm_splash(void)
{
    static const char *const W = "MELODYMIAOU";
    int32_t t = (int32_t)(fm1_ms - mm.t0), x, y, i, rows;
    rows = t < 500 ? 0 : (t - 500) / 80;                                     /* the landscape: rows from the bottom */
    if (rows > 10) rows = 10;
    if (rows > 0)
        draw_room(rm.n, 0, 0);
    for (y = 0; y < 80 - rows * IS_T; y++)                                   /* the rings, rushing out */
        for (x = 0; x < 80; x++) {
            int32_t d = x - 40 > 0 ? x - 40 : 40 - x, e = y - 40 > 0 ? y - 40 : 40 - y;
            d = d > e ? d : e;
            fsh(x, y, (((d - t / 25) >> 2) & 1) ? 3u : 2u);
        }
    if (rows > 0 && rows < 10) {                                             /* (the row arriving: a bounce of dust) */
        int32_t yy = 80 - rows * IS_T;
        for (x = 0; x < 80; x += 3)
            fsh(x + ((t / 40 + x) % 3), yy - 1 - ((x * 7 + t / 30) % 3), 0);
    }
    if (t >= 1150) {                                                         /* the logo's band */
        int32_t h = t < 1300 ? (t - 1150) * 26 / 150 : 26;
        frect(0, 0, 80, h, 0);
        frect(0, h, 80, 1, 3);
    }
    for (i = 0; i < 11; i++) {                                               /* the letters, one a note */
        char c[2] = {W[i], 0};
        const char *line = i < 6 ? "MELODY" : "MIAOU";
        int32_t k = i < 6 ? i : i - 6, land = 1300 + i * 150, p, tx, ty, j;
        tx = 40 - ftext_w(line, 2) / 2;
        for (j = 0; j < k; j++) {
            char cc[2] = {line[j], 0};
            tx += ftext_w(cc, 2);
        }
        ty = i < 6 ? 3 : 14;
        if (t < land - 250)
            continue;
        p = t - (land - 250);                                                /* 0..250: on its way */
        if (p < 250) {
            int32_t q = 250 - p;
            if (i < 6) ty -= q * q / 1600;                                   /* MELODY: drops */
            else tx += (k & 1 ? 1 : -1) * q * q / 700;                       /* MIAOU: flies in from the sides */
        } else if (p < 350) {
            ty -= (p - 250) < 50 ? 2 : 1;                                    /* (a little bounce) */
        }
        ftext(tx, ty, c, p >= 250 && p < 400 ? 1u : 3u, 2);                  /* (it glints as it lands) */
    }
    if (t >= 3000 && t < 3140) {                                             /* the flash */
        frect(0, 27, 80, 53, (t / 35) & 1 ? 0u : 1u);
        return;
    }
    if (t >= 3000) {                                                         /* the hero lands, the stars spin */
        int32_t ct = t - 3140, cy = 36 - (ct < 200 ? (200 - ct) / 5 : 0), r = ct < 600 ? 30 - ct / 25 : 6 + ((t / 120) & 1);
        for (i = 0; i < 8; i++) {
            static const int8_t CS[8][2] = {{16, 0}, {11, 11}, {0, 16}, {-11, 11}, {-16, 0}, {-11, -11}, {0, -16}, {11, -11}};
            int32_t a = (i + t / 90) & 7;
            mspr(((t / 100 + i) & 1) ? IS_STAR : IS_STAR0, 37 + CS[a][0] * r / 16, cy + 3 + CS[a][1] * r / 16, 0, 0);
        }
        fspr(ct > 700 && ((t / 300) & 1) ? MSP_MINI_HAPPY : MSP_MINI_FRONT, 36, cy, 0);
    }
    if (t >= SPLASH_TUNE_MS + 2 * 4 * 60000 / MM_THEME_BPM - 800) {         /* the menu rises: the title (with the */
        int32_t yb = 80 - (t - (int32_t)(SPLASH_TUNE_MS + 2 * 4 * 60000 / MM_THEME_BPM - 800)) * 33 / 800;   /* theme) */
        if (yb < 47) yb = 47;
        if (yb < 47) yb = 47;
        box(2, yb, 76, 80 - yb);
    }
}
static void draw_title(void)
{
    uint32_t t = fm1_ms - mm.t0;
    draw_room(rm.n, 0, 0);
    frect(0, 0, 80, 26, 0);
    frect(0, 26, 80, 1, 3);
    ftext_c(3, "MELODY", 3, 2);
    ftext_c(14, "MIAOU", 3, 2);
    fspr((t / 2600u) % 5u == 4u ? MSP_MINI_HAPPY : MSP_MINI_FRONT, 36, 36, 0);
    box(2, 47, 76, 32);
    {   /* the choices: the game (CONTINUER, NOUVEAU / COMMENCER), the studio */
        uint32_t i, n = title_n();
        for (i = 0; i < n; i++) {
            uint32_t it = title_item(i);
            const char *w = it == TI_CONT ? TR("CONTINUER", "CONTINUE") : it == TI_NEW ?
                            (mm.saved ? TR("NOUVEAU", "NEW GAME") : TR("JOUER", "PLAY")) : "STUDIO";
            int32_t y = (n == 2u ? 53 : 50) + (int32_t)i * 7;
            if (i == mm.pick)
                frect(4, y - 1, 72, 7, 1);
            ftext_c(y, w, 3, 1);
        }
    }
    if ((t / 500u) & 1u)
        ftext_c(71, TR("JOUE UNE NOTE", "PLAY A NOTE"), 2, 1);
}
static void draw_options(void)
{
    static const char *const LIGHTS[2][3] = {{"FACILE", "NORMAL", "DIFFICILE"}, {"EASY", "NORMAL", "HARD"}};
    static const char *const MUSIC[2][5] = {{"COUPEE", "DOUCE", "NORMALE", "FORTE", "TRES FORTE"},
                                            {"OFF", "SOFT", "NORMAL", "LOUD", "LOUDER"}};
    static const char *const MEL[2][5] = {{"TRES DOUCE", "DOUCE", "NORMALE", "FORTE", "TRES FORTE"},
                                          {"SOFTER", "SOFT", "NORMAL", "LOUD", "LOUDER"}};
    uint32_t L = mm.lang & 1u;
    paper();
    ftext_c(3, "OPTIONS", 3, 1);
    frect(2, 9, 76, 1, 2);
    {   /* five rows, four seen: the list scrolls with the choice */
        const char *lab[5], *val[5];
        int32_t top = mm.opt_sel > 3u ? 1 : 0, r;
        lab[0] = TR("DIFFICULTE", "DIFFICULTY"); val[0] = LIGHTS[L][mm.opt_lights];
        lab[1] = TR("MUSIQUE", "MUSIC");          val[1] = MUSIC[L][mm.opt_music % 5u];
        lab[2] = TR("MELODIE", "MELODY");         val[2] = MEL[L][mm.opt_mel % 5u];
        lab[3] = TR("LANGUE", "LANGUAGE");        val[3] = TR("FRANCAIS", "ENGLISH");
        lab[4] = TR("TOUT EFFACER", "ERASE ALL"); val[4] = TR("TOUCHE 3 SEC", "HOLD A KEY");
        for (r = 0; r < 4; r++) {
            int32_t i = top + r, y = 10 + 15 * r;
            if (i == (int32_t)mm.opt_sel)
                frect(3, y, 74, 15, 1);
            ftext_c(y + 1, lab[i], 3, 1);
            if (i == 4 && mm.opt_sel == 4u && mm.erase_ms) {                 /* held: the bar fills in 3 s */
                uint32_t w = (fm1_ms - mm.erase_ms) * 60u / 3000u;
                frect(10, y + 9, 60, 3, 2);
                frect(10, y + 9, (int32_t)(w > 60u ? 60u : w), 3, 3);
            } else {
                ftext_c(y + 8, val[i], 2, 1);
            }
        }
    }
    ftext_c(72, "K1 K2  ENV", 2, 1);
}
static void draw_intro(void)                                                 /* a region: its name */
{
    char b[12] = "REGION ";                                                  /* (the same word in English) */
    draw_room(rm.n, 0, 0);
    draw_cat(0, 0);
    box(4, 24, 72, 30);
    b[7] = (char)('1' + rm.R->region);
    b[8] = 0;
    ftext_c(28, b, 2, 1);
    ftext_c(37, (mm.lang ? IS_REGION_EN : IS_REGION_NAME)[rm.R->region % IS_NREGION], 3, 1);

}
static void draw_banner(const char *title, uint32_t s)
{
    box(0, 0, 80, 22);
    ftext_c(4, title, 3, 1);
    ftext_c(13, STYLE_NAME[s % SY_COUNT], 3, 1);
}
static const char *mm_note_name(uint32_t k)
{
    static const char *const N[2][12] = {{"DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI"},
                                         {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}};   /* (2.7: the
                                                                     * regions' keys are sharp keys) */
    return N[mm.lang & 1u][(k + 5u) % 12u];
}
/* a chord's keys: rings over their names */
static void chord_names(uint32_t c, int32_t y, int lit)
{
    uint32_t k, n = bits(c), i = 0;
    int32_t x0 = 40 - ((int32_t)n * 16 - 11) / 2 - 1;
    for (k = 0; k < 27u; k++)
        if ((c >> k) & 1u) {
            int32_t nx = x0 + (int32_t)i++ * 16;
            mspr(lit ? IS_RINGLIT : IS_RING, nx, y, 0, 0);
            ftext(nx + 2 - ftext_w(mm_note_name(k), 1) / 2, y + 6, mm_note_name(k), 3, 1);
        }
}
static void draw_book(void)
{
    uint32_t n = mm_nstyle(), i;
    paper();
    ftext_c(4, TR("MES STYLES", "MY STYLES"), 3, 1);
    frect(2, 11, 76, 1, 2);
    if (!n) {
        ftext_c(30, TR("PAS ENCORE", "NO STYLE"), 3, 1);
        ftext_c(38, TR("DE STYLE", "YET"), 3, 1);
        return;
    }
    for (i = 1; i <= n; i++) {
        int32_t y = 13 + (int32_t)(i - 1u) * 7;
        if (i == mm.book_sel)
            frect(3, y - 1, 74, 7, 1);
        ftext(8, y, STYLE_NAME[i], 3, 1);
    }
    if (book_style())
        chord_names(style_chord(book_style()), 58, mv.busy && mv.phase == 1u);
    if (mm.bravo_t)
        ftext_c(73, "BRAVO !", 3, 1);
    else
        ftext_c(73, TR("PLAY: ECOUTE", "PLAY: LISTEN"), 2, 1);
}
/* 2.8, the end. The moon at night: the cat on it, the six birds fly in one by one, each a note, then they all sing the
 * theme. Then the cast, a bar a card, as a film's end: the cat, the birds, the enemies, the six bosses, who had the idea,
 * and who made it. FIN. */
static void end_sky(uint32_t t)
{
    uint32_t k;
    frect(0, 0, 80, 80, 3);
    for (k = 0; k < 26u; k++) {
        uint32_t h = hsh((int32_t)k, 7);
        fsh((int32_t)(h % 80u), (int32_t)((h / 80u) % 46u), ((t / 280u + k) % 5u) == 0u ? 1u : 0u);
    }
}
static void end_moon(void)
{
    int32_t y;
    for (y = 48; y < 80; y++) {
        int32_t dy = y - 118, w = 0;
        while ((w + 1) * (w + 1) + dy * dy <= 70 * 70) w++;
        frect(40 - w, y, 2 * w, 1, 1);
    }
    frect(14, 60, 6, 2, 2); frect(15, 59, 4, 1, 2); frect(52, 66, 8, 2, 2); frect(53, 65, 6, 1, 2);
    frect(33, 72, 5, 2, 2); frect(64, 56, 3, 1, 2);
}
static void end_disc(int32_t cx, int32_t cy, int32_t r, uint32_t sh)   /* a spotlight behind the actor */
{
    int32_t y;
    for (y = -r; y <= r; y++) {
        int32_t w = 0;
        while ((w + 1) * (w + 1) + y * y <= r * r) w++;
        frect(cx - w, cy + y, 2 * w + 1, 1, sh);
    }
}
static void end_horns(int32_t x, int32_t y)                /* a hand, horns up */
{
    static const uint8_t H[7] = {0x11, 0x11, 0x15, 0x1F, 0x1F, 0x0E, 0x0E};
    int32_t r, c;
    for (r = 0; r < 7; r++)
        for (c = 0; c < 5; c++)
            if ((H[r] >> (4 - c)) & 1u)
                frect(x + c, y + r, 1, 1, 0);
}
static void draw_end(void)
{
    static const int8_t SLOT[6][2] = {{6, 42}, {15, 31}, {26, 24}, {47, 24}, {58, 31}, {67, 42}};
    uint32_t t = fm1_ms - mm.t0, i, beat = t / (END_BAR / 4u);
    end_sky(t);
    if (t < END_CAST_MS) {                                                   /* the moon */
        end_moon();
        fspr(t >= 2u * END_BAR && (beat & 1u) ? MSP_CAT_HAPPY : MSP_CAT_D0, 34,
             36 - (int32_t)(t >= 2u * END_BAR && (beat & 1u)), 0);
        for (i = 0; i < 6u; i++) {
            uint32_t ta = 700u + i * 450u;
            int32_t sx = SLOT[i][0], sy = SLOT[i][1];
            if (t + 600u < ta)
                continue;
            if (t < ta) {                                                    /* flying in */
                int32_t p = (int32_t)(t + 600u - ta), fx = i < 3u ? -10 : 90;
                fspr((t / 90u) & 1u ? MSP_FLY0 : MSP_FLY1, fx + (sx - fx) * p / 600, -8 + (sy + 8) * p / 600, i < 3u ? 0u : 1u);
            } else {
                int sing = t - ta < 300u || (t >= 2u * END_BAR && ((beat + i) & 1u));
                fspr(sing ? MSP_BIRD_SING : MSP_BIRD, sx, sy - (sing ? 1 : 0), i >= 3u);
                if (t >= 2u * END_BAR && ((beat + i) % 4u) == 0u)
                    fspr(MSP_NOTE, sx + 2, sy - 6 - (int32_t)((t / 60u) % 4u), 0);
            }
        }
        return;
    }
    if (t < END_FIN_MS) {                                                    /* the cast */
        uint32_t c = (t - END_CAST_MS) / END_BAR, u = (t - END_CAST_MS) % END_BAR;
        int32_t drop = u < 240u ? (int32_t)(240u - u) / 24 : 0, a = (int32_t)((t / 250u) & 1u);
        if (c <= 8u && c != 1u)
            end_disc(40, 40, 20, 1u);                                        /* (a spotlight: dark actors show) */
        if (c == 0u) {
            fspr(a ? MSP_CAT_HAPPY : MSP_CAT_D0, 34, 34 - drop, 0);
        } else if (c == 1u) {
            for (i = 0; i < 6u; i++)
                fspr(((beat + i) & 1u) ? MSP_BIRD_SING : MSP_BIRD, 4 + 12 * (int32_t)i, 37 - drop - (int32_t)((beat + i) & 1u), i >= 3u);
        } else if (c == 2u) {
            mspr(a ? IS_ENEMY1 : IS_ENEMY0, 26, 36 - drop, 0, 0);
            mspr(a ? IS_ENEMY0 : IS_ENEMY1, 46, 36 - drop, 1, 0);
        } else if (c < 9u) {
            uint32_t r = c - 3u;
            mspr(IS_BOSSK0A + r * 2u + (uint32_t)a, 32, 32 - drop, 0, 0);
        } else if (c == 9u) {
            ftext_c(26, TR("IDEE ET JEU", "IDEA AND GAME"), 1, 1);
            ftext_c(40, "THEO", 0, 2);
        } else {                                                             /* the makers: two bars */
            ftext_c(14, "GAME PROUDLY", 0, 1);
            ftext_c(23, "MADE BY", 0, 1);
            ftext_c(37, "THEO", 0, 2);
            ftext_c(53, "AND ALEXIS", 0, 1);
            end_horns(24, 66 - (int32_t)(beat & 1u));
            fspr(MSP_HEART, 49, 66 + (int32_t)(beat & 1u), 0);
        }
        return;
    }
    end_moon();                                                              /* FIN */
    ftext_c(14, TR("FIN", "THE END"), 0, 2);
    fspr((beat & 1u) ? MSP_CAT_HAPPY : MSP_CAT_D0, 34, 36 - (int32_t)(beat & 1u), 0);
}
/* the studio: four parts of 16 steps, the cursor, where it plays; a note's height in its step; the cat dances */
static void draw_studio(void)
{
    static const char *const NM[2][4] = {{"M", "A", "B", "T"}, {"L", "C", "B", "D"}};   /* (melodie accords basse batterie) */
    uint32_t t, i;
    char b[12];
    uint32_t len = st_len(mm.st_trk), page;
    paper();
    /* the page: the cursor's; playing, where the cursor's part plays */
    page = song.playing ? (trk[mm.st_trk].seq_idx % len) / 16u : mm.st_step / 16u;
    ftext(3, 3, "STUDIO", 3, 1);
    frect(38, 1, 9, 8, 2);                                                   /* the song: 1..4 */
    b[0] = (char)('1' + mm.st_slot);
    b[1] = 0;
    ftext(40, 2, b, 0, 1);
    fmt_int(b, song.g[G_BPM]);
    ftext(78 - ftext_w(b, 1), 3, b, 3, 1);
    frect(2, 10, 76, 1, 2);
    for (t = 0; t < 4u; t++) {
        int32_t y = 13 + (int32_t)t * 10;
        if (t == mm.st_trk)
            frect(1, y - 1, 9, 10, 2);
        ftext(3, y + 2, NM[mm.lang & 1u][t], 3, 1);
        for (i = 0; i < 16u; i++) {
            uint32_t n = page * 16u + i, tl = st_len(t);
            const step_t *s = &trk[t].step[n % NSTEP];
            int32_t x = 12 + (int32_t)i * 4, h;
            uint32_t bg = (i & 3u) ? 0u : 1u;
            if (n >= tl) {                                                   /* past this part's end: it loops */
                frect(x + 1, y + 3, 1, 2, 1);
                continue;
            }
            if (song.playing && trk[t].seq_idx % tl == n)
                bg = 2u;
            frect(x, y, 3, 8, bg);
            if (s->time == ST_NOTE && s->n) {                                /* its height: the pitch (drums: all) */
                h = t == 3u ? 8 : 2 + (int32_t)(s->note[s->n - 1u] % 24u) / 4;
                if (h > 8) h = 8;
                frect(x, y + 8 - h, 3, h, 3);
            } else if (s->time == ST_TIE) {                                  /* held: the note's line goes on */
                uint32_t b = n;
                while (b > 0u && trk[t].step[b].time == ST_TIE)
                    b--;
                h = 4;
                if (trk[t].step[b].time == ST_NOTE && trk[t].step[b].n)
                    h = t == 3u ? 8 : 2 + (int32_t)(trk[t].step[b].note[trk[t].step[b].n - 1u] % 24u) / 4;
                if (h > 8) h = 8;
                frect(i ? x - 1 : x, y + 8 - h, i ? 4 : 3, 2, 3);
            }
            if (t == mm.st_trk && n == mm.st_step && ((fm1_ms / 300u) & 1u)) {   /* the cursor */
                frect(x - 1, y - 1, 5, 1, 3);
                frect(x - 1, y + 8, 5, 1, 3);
            }
        }
    }
    frect(2, 54, 76, 1, 2);
    {   /* the cursor part's pages: 1..4 small blocks, the one shown full */
        uint32_t pg;
        for (pg = 0; pg < len / 16u; pg++) {
            int32_t x = 50 + (int32_t)pg * 7;
            if (pg == page)
                frect(x, 57, 6, 4, 3);
            else
                frect(x, 57, 6, 1, 2), frect(x, 60, 6, 1, 2), frect(x, 57, 1, 4, 2), frect(x + 5, 57, 1, 4, 2);
        }
    }
    ftext(3, 58, mm.st_style >= ST_NSTY ? "THEME" : ST_STY[mm.st_style % ST_NSTY].name, 3, 1);
    {   /* (this song plays in the game: where) */
        static const char *const RS[2][6] = {{"ILES", "PORT", "MONTAGNE", "JARDINS", "NUIT", "LUNE"},
                                            {"ISLES", "HARBOUR", "MOUNTAIN", "GARDENS", "NIGHT", "MOON"}};
        uint32_t r;
        for (r = 0; r < 6u; r++)
            if (studio_region(r) == mm.st_slot + 1u) {
                char b2[16];
                str_cpy(b2, "> ", sizeof b2);
                str_cpy(b2 + 2, RS[mm.lang & 1u][r], sizeof b2 - 2u);
                ftext(3, 73, b2, 2, 1);
                break;
            }
    }
    {   /* the keys: JOUE (they only sound), PAS (at the cursor), REC (as it plays) */
        static const char *const MD[2][3] = {{"JOUE", "PAS", "REC"}, {"JAM", "STEP", "REC"}};
        if (mm.st_rec != 2u || (fm1_ms / 400u) & 1u || !song.playing)
            ftext(3, 66, MD[mm.lang & 1u][mm.st_rec % 3u], mm.st_rec ? 3u : 2u, 1);
    }
    {   /* the cat: he dances when it plays, the style's clothes */
        int32_t x = 58, y = 64, dx = 0, dy = 0;
        uint32_t id = MSP_MINI_FRONT, fl = 0;
        if (song.playing) {
            uint32_t v = style_dance(ST_STY[mm.st_style % ST_NSTY].dance, &dx, &dy);
            id = v & 255u;
            fl = v >> 8;
        }
        x += dx;
        y += dy;
        fspr(id, x, y, fl);
        frect(x, y - 1, 8, 2, 3);                                            /* the pirate: his bandana, its knot, */
        frect(x + 7, y + 1, 2, 1, 3);
        frect(x + 8, y + 2, 1, 2, 3);
        frect(x + 1, y + 3, 3, 2, 3);                                        /* the patch */
    }
}
/* 2.4, the styles' kitsch: each its show over the whole screen while it plays */
static uint32_t shade_at(int32_t x, int32_t y)
{
    uint16_t v;
    uint32_t k;
    if (x < 0 || y < 0 || x >= 80 || y >= 80)
        return 0;
    v = mm_fb[y * 80 + x];
    for (k = 0; k < 4u; k++)
        if (GB[k] == v)
            return k;
    return 1;
}
static void draw_style_fx(void)
{
    uint32_t e = STYLE_T - mm.style_t, k;
    int32_t cx, cy, x, y, i;
    if (!mm.style_t || mm.st != ST_PLAY)
        return;
    cat_px(&cx, &cy);
    cx += 4;
    cy += 4;
    switch (mm.style) {
    case SY_DISCO: {                                       /* the mirror ball comes down, its spots sweep the floor */
        int32_t by = e < 20u ? -8 + (int32_t)e : 12;
        for (y = 0; y < by - 5; y++) fsh(40, y, 3);
        for (y = -5; y <= 5; y++)
            for (x = -5; x <= 5; x++)
                if (x * x + y * y <= 26)
                    fsh(40 + x, by + y, (((x + 6 + (int32_t)(e / 3u)) >> 1) + ((y + 6) >> 1)) & 1 ? 0u : 1u);
        fsh(38, by - 3, 0);
        for (k = 0; k < 7u; k++) {
            uint32_t h = hsh((int32_t)k, 77);
            x = (int32_t)((h % 70u + e * (k + 2u)) % 76u) + 2;
            y = (int32_t)((h / 70u % 50u + e * (k & 1u ? 1u : 2u)) % 56u) + 22;
            frect(x, y, 3, 2, 0);
            if ((e / 4u + k) & 1u) fsh(x + 1, y - 1, 0);
        }
        break;
    }
    case SY_ROCK:                                          /* the amps, the flames */
        for (i = 0; i < 2; i++) {
            int32_t ax = i ? 66 : 2;
            frect(ax, 46, 12, 24, 3);
            frect(ax + 1, 47, 10, 4, 2);
            for (y = 53; y < 69; y += 2)
                for (x = ax + 1; x < ax + 11; x += 2) fsh(x, y, 2);
            frect(ax + 3, 41, 6, 5, 3);
        }
        for (x = 14; x < 66; x++) {
            int32_t h = (int32_t)(hsh(x, (int32_t)(e / 2u)) % 9u) + 3;
            for (y = 80 - h; y < 80; y++) fsh(x, y, y < 80 - h + 2 ? 1u : y < 78 ? 2u : 3u);
        }
        break;
    case SY_PUNK:                                          /* the screen tears: bands slide, a safety pin flies */
        for (k = 0; k < 4u; k++) {
            int32_t yy = (int32_t)(hsh((int32_t)k, (int32_t)(e / 3u)) % 72u), d = (k & 1u) ? 3 : -3;
            for (y = yy; y < yy + 4 && y < 80; y++) {
                uint32_t row[80];
                for (x = 0; x < 80; x++) row[x] = shade_at((x - d + 80) % 80, y);
                for (x = 0; x < 80; x++) fsh(x, y, row[x]);
            }
        }
        x = (int32_t)(e * 2u % 90u) - 5;
        y = 20 + (int32_t)(e % 30u);
        frect(x, y, 8, 1, 3); frect(x, y + 2, 8, 1, 3); frect(x + 7, y, 1, 3, 3); frect(x - 1, y - 1, 2, 2, 2);
        break;
    case SY_GROOVE:                                        /* a heat wave, flowers bloom round him */
        for (y = 0; y < 80; y += 1) {
            int32_t d = ((y + (int32_t)e) / 3) % 4;
            d = d == 3 ? 1 : d;
            d -= 1;
            if (d && (y & 1)) {
                uint32_t row[80];
                for (x = 0; x < 80; x++) row[x] = shade_at((x - d + 80) % 80, y);
                for (x = 0; x < 80; x++) fsh(x, y, row[x]);
            }
        }
        for (k = 0; k < 8u; k++) {
            static const int8_t C8[8][2] = {{16, 0}, {11, 11}, {0, 16}, {-11, 11}, {-16, 0}, {-11, -11}, {0, -16}, {11, -11}};
            int32_t r = e < 30u ? (int32_t)e / 2 : 15, fx2 = cx + C8[k][0] * r / 16, fy = cy + C8[k][1] * r / 16;
            fsh(fx2, fy, 3); fsh(fx2 - 1, fy, 0); fsh(fx2 + 1, fy, 0); fsh(fx2, fy - 1, 0); fsh(fx2, fy + 1, 0);
        }
        break;
    case SY_TECHNO:                                        /* the strobe, the lasers */
        if ((e / 3u) % 4u == 0u)
            for (y = 0; y < 80; y++)
                for (x = 0; x < 80; x++) fsh(x, y, 3u - shade_at(x, y));
        for (k = 0; k < 4u; k++) {
            int32_t sx = (k & 1u) ? 79 : 0, sy = (k & 2u) ? 79 : 0, n;
            int32_t tx = 40 + (int32_t)((hsh((int32_t)k, (int32_t)(e / 6u)) % 60u)) - 30, ty = 40;
            for (n = 0; n <= 40; n++) fsh(sx + (tx - sx) * n / 40, sy + (ty - sy) * n / 40, 0);
        }
        break;
    default: {                                             /* HIP-HOP: the boombox, its speakers bump; a tag on the wall */
        int32_t bx = cx - 9, byy = cy + 6, p = (e / 5u) & 1u;
        frect(bx, byy, 18, 8, 3);
        frect(bx + 5, byy - 2, 8, 2, 3);
        for (i = 0; i < 2; i++) {
            int32_t sx = bx + (i ? 13 : 4);
            for (y = -2 - p; y <= 2 + p; y++)
                for (x = -2 - p; x <= 2 + p; x++)
                    if (x * x + y * y <= 5 + p * 3) fsh(sx + x, byy + 4 + y, (x * x + y * y <= 1) ? 3u : 1u);
        }
        frect(bx + 7, byy + 2, 4, 2, 0);
        for (k = 0; k < 26u && e > 10u; k++) {
            uint32_t h = hsh((int32_t)k, 9);
            fsh(4 + (int32_t)(h % 20u), 12 + (int32_t)(h / 20u % 10u), (k & 3u) ? 3u : 2u);
        }
        break;
    }
    }
}
/* the boss's card: CAT VS BOSS, a flash of lightning between them */
static void draw_vs(void)
{
    uint32_t r = rm.R->region % IS_NREGION;
    int32_t t = (int32_t)(fm1_ms - (mm.vs_ms - 2200u)), sl = t < 300 ? (300 - t) / 6 : 0, y;
    frect(0, 22, 80, 36, 3);
    for (y = 22; y < 58; y += 3) frect(0, y, 80, 1, 2);
    fspr(MSP_MINI_FRONT, 10 - sl, 34, 0);
    mspr(IS_BOSSK0A + r * 2u + ((t / 200) & 1), 54 + sl, 30, 0, 0);
    if (t > 300) {                                         /* the lightning */
        int32_t x = 40, k;
        for (k = 0; k < 6; k++) { frect(x, 25 + k * 5, 2, 5, 0); x += (k & 1) ? 3 : -3; }
        ftext_c(37, "VS", ((t / 120) & 1) ? 0u : 1u, 2);
    }
    if (t > 600) {
        static const char *const NAME[2][6] = {
            {"LE CRABE BEMOL", "LE GOELAND FAUX", "LE YETI GRINCANT", "LA CHENILLE AIGRE", "LE HIBOU DESACCORDE", "LE ROI FAUSSE-NOTE"},
            {"THE FLAT CRAB", "THE FALSE GULL", "THE CREAKY YETI", "THE SOUR CATERPILLAR", "THE OUT-OF-TUNE OWL", "KING WRONG-NOTE"}};
        const char *nm = NAME[mm.lang & 1u][r];
        if (ftext_w(nm, 1) <= 78) {
            frect(0, 50, 80, 8, 0);
            ftext_c(51, nm, 3, 1);
        } else {                                           /* (too long: on two lines, cut at a space) */
            char a2[24], b2[24];
            uint32_t n = str_len(nm), cut = n / 2u, i;
            while (cut > 0u && nm[cut] != ' ') cut--;
            if (!cut) cut = n / 2u;
            for (i = 0; i < cut && i < 23u; i++) a2[i] = nm[i];
            a2[i] = 0;
            str_cpy(b2, nm + cut + 1u, sizeof b2);
            frect(0, 46, 80, 13, 0);
            ftext_c(47, a2, 3, 1);
            ftext_c(53, b2, 3, 1);
        }
    }
}
/* the studio's GLO: where this song goes in the game, then the yes */
static void draw_glo(void)
{
    static const char *const RG[2][6] = {{"LES ILES", "LE PORT", "LA MONTAGNE", "LES JARDINS", "LA NUIT", "LA LUNE"},
                                        {"THE ISLES", "THE HARBOUR", "THE MOUNTAIN", "THE GARDENS", "THE NIGHT", "THE MOON"}};
    uint32_t pk = mm.glo_pick % 20u, L = mm.lang & 1u;
    const char *head, *item;
    if (mm.st != ST_STUDIO || !mm.glo_state)
        return;
    if (pk == 0u) head = TR("DANS LE JEU", "IN THE GAME"), item = TR("NON", "NO");
    else if (pk <= 6u) head = TR("MUSIQUE DE", "MUSIC OF"), item = RG[L][pk - 1u];
    else if (pk <= 12u) head = TR("LE BOSS DE", "THE BOSS OF"), item = RG[L][pk - 7u];
    else if (pk <= 18u) head = TR("ACCORD (A) DU", "CHORD (A) OF"), item = STYLE_NAME[pk - 12u];
    else head = TR("LES MIAORS", "THE MIAORS"), item = TR("D'ORIGINE", "AS BEFORE");
    box(4, 18, 72, 40);
    ftext_c(21, head, 3, 1);
    frect(6, 29, 68, 9, 3);
    ftext_c(31, item, 0, 1);
    ftext(8, 31, "<", 0, 1);
    ftext(68, 31, ">", 0, 1);
    ftext_c(42, "OCT - / OCT +", 2, 1);
    if ((fm1_ms / 400u) & 1u)
        ftext_c(49, TR("SAVE : OUI", "SAVE: YES"), 3, 1);
}
static void draw_tag(void)
{
    int32_t w;
    if (!mm.tag || !mm.tag_ms || fm1_ms - mm.tag_ms > 1300u)
        return;
    w = ftext_w(mm.tag, 1);
    box(0, 0, w + 7, 11);
    ftext(3, 3, mm.tag, 3, 1);
}
static void draw_lives(void)                               /* DIFFICILE: the cat's lives, little heads, top right */
{
    static const uint8_t HEAD[5] = {0x11, 0x1F, 0x15, 0x1F, 0x0E};          /* ears, eyes, chin (5 x 5) */
    uint32_t i, r, c, n = mm.lives > 9u ? 9u : mm.lives;
    int32_t x0;
    if (mm.opt_lights < 2u || mm.st != ST_PLAY || !n)
        return;
    x0 = 80 - (int32_t)n * 6 - 1;
    frect(x0 - 1, 0, (int32_t)n * 6 + 2, 7, 3u);
    for (i = 0; i < n; i++) {
        if (i == n - 1u && mm.life_ms && fm1_ms - mm.life_ms < 2000u && ((fm1_ms / 150u) & 1u))
            continue;                                                        /* (the life just won blinks) */
        if (i == n - 1u && mm.over_ms && ((fm1_ms / 150u) & 1u))
            continue;
        for (r = 0; r < 5u; r++)
            for (c = 0; c < 5u; c++)
                if ((HEAD[r] >> (4u - c)) & 1u)
                    frect(x0 + (int32_t)(i * 6u + c), 1 + (int32_t)r, 1, 1, 0u);
    }
}
static void draw_lis(void)                                                   /* K4: the style played */
{
    int32_t oy, cx, cy;
    if (!mm.lis || mm.st != ST_PLAY)
        return;
    cat_px(&cx, &cy);
    oy = cy < 40 ? 56 : 0;
    box(0, oy, 80, 24);
    chord_names(style_chord(mm.lis % SY_COUNT), oy + 4, mv.busy && mv.phase == 1u);
}

static char *u2s(char *o, uint32_t v)
{
    char b[12];
    int n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11);
    while (n) *o++ = b[--n];
    *o = 0;
    return o;
}
/* LFO: what the sound does: PLAY, layers, options, voices; CPU, voices shed, cores; each part's level / voices; each
 * part's loudest output over the last second (dB, 6 a bit) */
static void draw_diag(void)
{
    static char l[6][24];
    static int32_t pkhold[NTRK];
    static uint32_t pkt;
    char *o;
    uint32_t k, i, n, nv = 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            nv += trk[k].v[i].active && trk[k].v[i].stage != 4u;
    o = l[0];
    *o++ = 'P'; o = u2s(o, song.playing != 0); *o++ = ' ';
    *o++ = 'L'; o = u2s(o, mu.layers); *o++ = ' ';
    *o++ = 'M'; o = u2s(o, mm.opt_music); o = u2s(o, mm.opt_mel); *o++ = ' ';
    *o++ = 'V'; o = u2s(o, nv);
    o = l[1];
#if defined(SHED_TICKS)
    *o++ = 'C'; o = u2s(o, song.cpu_q8 * 100u / 256u); *o++ = ' ';
    *o++ = 'S'; o = u2s(o, shed_count % 10000u);
#if FELUCCA_CPU2
    *o++ = ' '; *o++ = 'K'; o = u2s(o, fm1_c1_on ? 2u : 1u);
#endif
#else
    *o++ = 'C'; *o++ = '-';
#endif
    *o = 0;
    for (k = 0; k < NTRK; k++) {
        o = k & 1u ? o : l[2u + k / 2u];
        o = u2s(o, k);
        *o++ = ':';
        if (trk[k].p[P_MUTE]) *o++ = 'M';
        o = u2s(o, (uint32_t)trk[k].p[P_LEVEL]);
        *o++ = '/';
        for (i = 0, n = 0; i < NVOICE; i++) n += trk[k].v[i].active && trk[k].v[i].stage != 4u;
        o = u2s(o, n);
        *o++ = ' ';
        *o = 0;
    }
    for (k = 0; k < NTRK; k++) {
        if (trk[k].peak > pkhold[k]) pkhold[k] = trk[k].peak;
        trk[k].peak = 0;
    }
    if (fm1_ms - pkt > 1000u) {
        for (k = 0; k < NTRK; k++) {
            uint32_t v = (uint32_t)pkhold[k], b = 0;
            while (v) { b++; v >>= 1; }
            o = k & 1u ? o : l[4u + k / 2u];
            o = u2s(o, k); *o++ = '='; o = u2s(o, b * 6u); *o++ = ' '; *o = 0;
            pkhold[k] = 0;
        }
        pkt = fm1_ms;
    }
    frect(0, 30, 80, 50, 3);
    for (k = 0; k < 6u; k++)
        ftext(1, 31 + 8 * (int32_t)k, l[k], k >= 4u ? 1u : 0u, 1);
}

static void mm_render(void)
{
    uint32_t k;
    for (k = 0; k < 4u; k++)
        GB[k] = p565(GB_RGB[k]);
    switch (mm.st) {
    case ST_TITLE: draw_title(); break;
    case ST_SPLASH: draw_mm_splash(); break;
    case ST_OPT: draw_options(); break;
    case ST_INTRO: draw_intro(); break;
    case ST_BOOK: draw_book(); break;
    case ST_END: draw_end(); break;
    case ST_STUDIO: draw_studio(); draw_glo(); break;
    default:
        draw_world();
        if (mm.st == ST_DONE) {
            uint32_t t = fm1_ms - mm.t0;
            int32_t cx, cy;
            cat_px(&cx, &cy);
            for (k = 0; k < 14u; k++) {                                      /* the boss bursts into stars */
                uint32_t h = hsh((int32_t)k, (int32_t)rm.n);
                int32_t r = (int32_t)((t / 40u) % 40u), a = (int32_t)(h % 360u);
                int32_t dx = (a < 90 ? a : a < 180 ? 180 - a : a < 270 ? -(a - 180) : -(360 - a)) * r / 90;
                int32_t dy = (a < 180 ? (a < 90 ? 90 - a : -(a - 90)) : (a < 270 ? -(270 - a) : a - 270)) * r / 90;
                fsh(40 + dx / 2, 30 + dy / 2, (k & 1u) ? 0u : 3u);
            }
            if (rm.R->boss)                                                  /* a boss down: confetti */
                for (k = 0; k < 24u; k++) {
                    uint32_t h = hsh((int32_t)k, 31);
                    int32_t x = (int32_t)(h % 80u) + (int32_t)((t / 90u + k) % 3u) - 1;
                    int32_t y = (int32_t)((h / 80u % 80u + t / 25u * (1u + (k & 1u))) % 90u) - 8;
                    frect(x, y, (k & 2u) ? 2 : 1, (k & 2u) ? 1 : 2, (k % 3u == 0u) ? 0u : (k % 3u == 1u) ? 2u : 3u);
                }
            /* (2.6.1: no BRAVO box: the confetti, the horn and the dance say it) */
        } else if (mm.st == ST_PLAY && mm.vs_ms) {
            draw_vs();
        } else if (mm.st == ST_TEACH) {
            draw_banner(TR("NOUVEAU STYLE", "NEW STYLE"), rm.R->region + 1u);
            draw_bubbles();
        } else if (mm.st == ST_LEARNT) {
            draw_banner(TR("STYLE APPRIS !", "STYLE LEARNT !"), rm.R->region + 1u);
        }
        draw_lis();
        draw_lives();
        break;
    }
    draw_tag();
    if (mm.diag)
        draw_diag();
    gb_quantize();
}

/* the rows that changed, to the LCD (41 rows of the grid at most at a time: the canvas holds 124 px) */
static void mm_flush(void)
{
    uint32_t sig[80], y = 0, x;
    for (y = 0; y < 80u; y++) {
        uint32_t h = 2166136261u;
        for (x = 0; x < 80u; x++)
            h = (h ^ mm_fb[y * 80u + x]) * 16777619u;
        sig[y] = h;
    }
    y = 0;
    while (y < 80u) {
        uint32_t y1, r;
        if (!mm_full && sig[y] == mm_rowsig[y]) {
            y++;
            continue;
        }
        y1 = y;
        while (y1 < 80u && y1 - y < 41u && (mm_full || sig[y1] != mm_rowsig[y1]))
            y1++;
        lcd_sync();
        for (r = y; r < y1; r++) {
            uint16_t *row = cv_px + (r - y) * 720u;
            const uint16_t *s = mm_fb + r * 80u;
            for (x = 0; x < 80u; x++) {
                uint16_t v = swap16(s[x]);
                row[x * 3u] = row[x * 3u + 1u] = row[x * 3u + 2u] = v;
            }
            for (x = 0; x < 240u; x++)
                row[240u + x] = row[480u + x] = row[x];
            mm_rowsig[r] = sig[r];
        }
        lcd_blit(0, y * 3u, 240u, (y1 - y) * 3u, cv_px);
        y = y1;
    }
    mm_full = 0;
}

/* the screen sleeps after 5 minutes without a hand (the battery); a knob, a key, a button wakes it */
static struct { uint8_t st; uint32_t t; } mm_scr;
static void m1_draw(void)
{
    uint32_t now = fm1_ms;
    int active = (int32_t)(now - mm.active_ms) < 1000;
    switch (mm_scr.st) {
    case 0:
        if ((int32_t)(now - mm.active_ms) >= 300000) {
            lcd_power(0);
            transport_req = 2;
            mm_scr.st = 1;
            mm_scr.t = now;
            return;
        }
        break;
    case 1:
        if (active && now - mm_scr.t >= 120u) {
            lcd_power(1);
            transport_req = 1;
            mm_scr.st = 2;
            mm_scr.t = now;
        }
        return;
    default:
        if (now - mm_scr.t < 120u)
            return;
        mm_scr.st = 0;
        mm_full = 1;
        mm_render();
        mm_flush();
        lcd_power(2);
        return;
    }
    if (!mm.dirty)
        return;
    mm.dirty = 0;
    mm_render();
    mm_flush();
}
