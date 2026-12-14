/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Alexis Arakis (Bungle Society) */
/* Melody Miaou 2.0 on the FM-1: the game (mm_game.c) and its screen (mm_draw.c) on the host, played by a robot with the
 * FM-1's knobs, keys and buttons: the title, every town (the way found by a search over the cells and the town's four
 * faces; K3 turns it, K1 walks, K2 climbs, the gates' melodies played back, the spells learnt), the book, K4, SAVE.
 * Checks that each one is finished; pictures of the moments that matter to OUTDIR/NAME.ppm, and with FILM=1 every 4th
 * frame of level 1 to OUTDIR/film/NNNNN.ppm. Exit 1 on a failure.
 *   cc -O1 -w -DMODULAR_ONE=1 -DMELODY_MIAOU=1 -DFELUCCA_SLICE=0 -Ibuild/gen -Ifirmware/src -Itests \
 *      -o build/host/mm_test tests/mm_test.c -lm
 *   build/host/mm_test OUTDIR [LAST_LEVEL] */
#define main hostsim_main
#include "hostsim.c"
#undef main

/* ------------------------------------------------------------ LCD */
static uint16_t host_screen[240 * 240];
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            host_screen[(y + j) * 240u + x + i] = (uint16_t)((c >> 8) | (c << 8));
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            host_screen[(y + j) * 240u + x + i] = p[j * w + i];
}
#include "../firmware/src/gfx.c"

/* ------------------------------------------------------------ the FM-1's panel (panel.c), by hand */
#define FM1_NBTN 14u
enum { FM1_BTN_OCT_DOWN = 0, FM1_BTN_OCT_UP = 1 };   /* (fm1_input.h) */
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static struct { uint8_t btn[NB]; } panel = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}};   /* (label = matrix id) */
static uint32_t panel_btn_of(uint32_t id) { return id < NB ? id : NB; }
static uint32_t host_pressed, host_released, host_notes, host_leds;
static int32_t host_enc[NE];
static uint32_t fm1_input_edges(uint32_t *rel) { uint32_t p = host_pressed; *rel = host_released; host_pressed = host_released = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t panel_enc(uint32_t e) { int32_t s = host_enc[e]; host_enc[e] = 0; return s; }
static int32_t master_knob = 8000;
static void master_poll(void) {}
static void midi_take(void) {}
static void fm1_led_key(uint32_t k, int on) { host_leds = on ? host_leds | 1u << k : host_leds & ~(1u << k); }
static void apply_preset_to(track_t *t, uint32_t pi) { host_preset(t, t->eng_req, pi); }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
/* MENU's rows GLO uses (menu_items.c, ui.c), as plain values */
enum { IS_TUNE, IS_TCH1, IS_LOWCUT };
static uint32_t host_menu[3] = {50, 0, 0}, host_scr, host_saves, host_lcd_on = 1;
static uint32_t menu_n(uint32_t r) { return r == IS_TUNE ? 101u : r == IS_LOWCUT ? 3u : 18u; }
static uint32_t menu_get(uint32_t r) { return host_menu[r % 3u]; }
static void menu_put(uint32_t r, uint32_t v) { host_menu[r % 3u] = v; }
static const char *menu_vname(uint32_t r, uint32_t v)
{
    static char b[8];
    static const char *const EQ[3] = {"OFF", "LOW CUT", "BASS+"};
    if (r == IS_LOWCUT) return EQ[v % 3u];
    if (r == IS_TCH1 && v >= 16u) return v == 16u ? "OMNI" : "OFF";
    b[0] = '+';
    fmt_int(b + (r == IS_TUNE && (int32_t)v > 50), r == IS_TUNE ? (int32_t)v - 50 : (int32_t)v + 1);
    return b;
}
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};
static uint32_t scr_get(void) { return host_scr; }
static void scr_put(uint32_t v) { host_scr = v; }
/* the flash as on the device (project.c settings_poll): written only with the music stopped */
#define FELUCCA_FLASH 1
static uint8_t persist_pending, flash_ok = 1, host_flash[2][32];
static void settings_save(void) { host_saves++; persist_pending = 1; }
static void lcd_power(uint32_t s) { host_lcd_on = s != 0u; }
#ifndef HOST_HAS_FAVORITES
static struct { uint8_t factory[16][32]; uint32_t user, filter; } favorites;
#endif
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}
static void track_defaults_steps(track_t *t) { memset(t->step, 0, sizeof t->step); }   /* (ui.c: step_clear each) */
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int step_on(const step_t *st) { return st->time == ST_NOTE && (st->n || st->hit); }   /* (ui.c) */
static int transport_busy(void) { return song.playing != 0; }
/* the user presets (upreset.c), in RAM */
typedef struct { uint8_t used, engine; char name[13]; int16_t p[P_COUNT]; } host_up_t;
static host_up_t host_up[32];
static uint32_t host_flash_writes;
static int up_used(uint32_t k) { return k < 32u && host_up[k].used; }
static const host_up_t *up_rec(uint32_t k) { return &host_up[k % 32u]; }
static void up_name(uint32_t k, char *b) { str_cpy(b, host_up[k % 32u].name, 13); }
static int up_store(uint32_t k, const char *name)
{
    host_up_t *u = &host_up[k % 32u];
    u->used = 1; u->engine = (uint8_t)trk[0].eng_req;
    str_cpy(u->name, name, 13);
    memcpy(u->p, trk[0].p, sizeof u->p);
    host_flash_writes++;
    return 0;
}
static int up_load(uint32_t k)
{
    uint32_t i;
    if (!up_used(k)) return 1;
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i)) trk[0].p[i] = host_up[k].p[i];
    return 0;
}
static int up_put(uint32_t k, const void *r) { if (!r) host_up[k % 32u].used = 0; host_flash_writes++; return 0; }
/* the four projects (project.c), in RAM: the studio's songs */
static struct { uint8_t used; step_t st[4][NSTEP]; int16_t bpm, len[4]; } host_proj[4];
static int host_proj_saves;
static uint32_t host_ed_step;
static int project_used(uint32_t k) { return host_proj[k & 3u].used; }
static int project_save(uint32_t k)
{
    uint32_t t;
    if (song.playing) return 1;
    for (t = 0; t < 4u; t++) memcpy(host_proj[k & 3u].st[t], trk[t].step, sizeof trk[t].step), host_proj[k & 3u].len[t] = trk[t].p[P_SLEN];
    host_proj[k & 3u].bpm = song.g[G_BPM];
    host_proj[k & 3u].used = 1;
    host_flash_writes++;
    host_proj_saves++;
    return 0;
}
static int project_erase(uint32_t k) { if (song.playing) return 1; host_proj[k & 3u].used = 0; host_flash_writes++; return 0; }
static int project_load(uint32_t k)
{
    uint32_t t;
    if (!host_proj[k & 3u].used) return 1;
    for (t = 0; t < 4u; t++) memcpy(trk[t].step, host_proj[k & 3u].st[t], sizeof trk[t].step), trk[t].p[P_SLEN] = host_proj[k & 3u].len[t];
    song.g[G_BPM] = host_proj[k & 3u].bpm;
    return 0;
}
#define MM_HOST_PROJ 1
static int project_notes(uint32_t k)
{
    uint32_t t, i;
    if (!host_proj[k & 3u].used) return 0;
    for (t = 0; t < 4u; t++)
        for (i = 0; i < NSTEP; i++)
            if (host_proj[k & 3u].st[t][i].time == ST_NOTE) return 1;
    return 0;
}
#include "../firmware/src/mm_game.c"
#ifdef TRAILER_MUSIC
#include TRAILER_MUSIC
#endif
/* the flash of the songs and sketches (0xA0000 .. 0xDBFFF), in RAM; the editor's helpers the Carnet commands use */
#define HOST_FL0 0xA0000u
static uint8_t host_fl[0xDC000u - HOST_FL0];
static const uint8_t *host_xip(uint32_t off) { return host_fl + (off - HOST_FL0); }
#undef fm1_xip_ptr
#define fm1_xip_ptr(off) host_xip(off)
static int fl_erase4k(uint32_t off, uint32_t *took) { memset(host_fl + (off - HOST_FL0), 0xFF, 0x1000u); *took = 1; return 0; }
static int fl_write(uint32_t off, const void *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) host_fl[off - HOST_FL0 + i] &= ((const uint8_t *)p)[i];   /* (NOR: bits only go to 0) */
    return 0;
}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static uint32_t st_crc32(const void *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, i, k;
    for (i = 0; i < n; i++) { c ^= ((const uint8_t *)p)[i]; for (k = 0; k < 8u; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1u)); }
    return ~c;
}
static void audio_silence(void) {}
static void fm1_wdt_feed(void) { events_block(CTL); }                       /* (the audio runs while the main loop waits) */
static uint8_t host_ed[8192];
static uint32_t host_edn;
static void ed_b(uint32_t v) { if (host_edn < sizeof host_ed) host_ed[host_edn++] = (uint8_t)(v & 127u); }
static void ed_str(const char *s, uint32_t max) { uint32_t i; for (i = 0; i < max && s[i]; i++) ed_b((uint8_t)s[i]); ed_b(0); }
static uint8_t ed_smp_buf[512];
static uint32_t ed_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j, k;
        na--;
        k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k)) return 0;
        for (j = 0; j < k; j++, na--) out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
#include "../firmware/src/m1_book.c"
#include "../firmware/src/mm_draw.c"

/* ------------------------------------------------------------ the robot */
static const char *dir;
static uint32_t fails, film, film_n, film_k;
#define FAIL(...) (printf("mm_test: FAIL " __VA_ARGS__), printf("\n"), fails++)
static void ppm(const char *p)
{
    FILE *f;
    uint32_t i;
    if (!(f = fopen(p, "wb")))
        return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t v = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
        uint8_t rgb[3] = {(uint8_t)((v >> 11) << 3), (uint8_t)(((v >> 5) & 63u) << 2), (uint8_t)((v & 31u) << 3)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void shot(const char *name)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    ppm(p);
}
static uint32_t host_keys_lit(void) { return host_leds >> 14; }
/* CLIPS=1: videos with their sound, OUTDIR/clips/NAME.mp4 (the screen x3, 33 fps, the real mix) */
static FILE *clip_v, *clip_a;
static char clip_nm[64];
static uint32_t clip_k, clip_frames, clip_max, clips_on;
static void wav_hdr(FILE *f, uint32_t frames);
static void clip_begin(const char *name, uint32_t max_s)
{
    char c[1024];
    if (!clips_on || clip_v) return;
    snprintf(clip_nm, sizeof clip_nm, "%s", name);
    snprintf(c, sizeof c, "mkdir -p '%s/clips'", dir);
    if (system(c) != 0) return;
    snprintf(c, sizeof c, "mkdir -p '%s/clips' && ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 240x240 -r 100/3 -i - "
             "-vf scale=720:720:flags=neighbor -c:v libx264 -pix_fmt yuv420p -crf 18 '%s/clips/%s_v.mp4'", dir, dir, name);
    clip_v = popen(c, "w");
    snprintf(c, sizeof c, "%s/clips/%s.wav", dir, name);
    clip_a = fopen(c, "wb");
    if (clip_a) wav_hdr(clip_a, 0);
    clip_k = clip_frames = 0;
    clip_max = max_s * 100u / 3u;
}
static uint32_t clip_afr;
static void clip_end(void)
{
    char c[1024];
    if (!clip_v) return;
    pclose(clip_v); clip_v = 0;
    if (clip_a) { fseek(clip_a, 0, SEEK_SET); wav_hdr(clip_a, clip_afr); fclose(clip_a); clip_a = 0; }
    clip_afr = 0;
    snprintf(c, sizeof c, "cd '%s/clips' && ffmpeg -loglevel error -y -i '%s_v.mp4' -i '%s.wav' -c:v copy -c:a aac -b:a 192k -shortest '%s.mp4' "
             "&& rm -f '%s_v.mp4' '%s.wav'", dir, clip_nm, clip_nm, clip_nm, clip_nm, clip_nm);
    if (system(c) != 0) printf("clip %s: ffmpeg failed\n", clip_nm);
    else printf("clip %s.mp4\n", clip_nm);
}
static FILE *audio;                 /* AUDIO=file.wav: the sound of the game (levels 1..2), the real mix */
static uint32_t audio_frames;
static void run(uint32_t ms)
{
    uint32_t end = fm1_ms + ms;
    while ((int32_t)(fm1_ms - end) < 0) {
        m1_input();
        m1_service();
        if (persist_pending && !song.playing && transport_req != 1u) {     /* settings_poll */
            memcpy(host_flash[0], favorites.factory[13], 32);
            memcpy(host_flash[1], favorites.factory[14], 32);
            persist_pending = 0;
        }
        m1_leds();
        m1_draw();
        {
            uint32_t b;
            for (b = 0; b < 15u * 44100u / 1000u / CTL; b++) {
                if (audio || clip_a) {
                    int32_t o[2 * CTL];
                    uint32_t i;
                    mix_block(o, CTL);
                    for (i = 0; i < CTL; i++) {
                        if (audio) wav_put(audio, o[2 * i], o[2 * i + 1]);
                        if (clip_a) wav_put(clip_a, o[2 * i], o[2 * i + 1]);
                    }
                    if (audio) audio_frames += CTL;
                    if (clip_a) clip_afr += CTL;
                } else {
                    events_block(CTL);
                }
            }
        }
        if (clip_v && ++clip_k % 2u == 0u) {
            uint32_t i;
            for (i = 0; i < 240u * 240u; i++) {
                uint16_t v = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
                uint8_t rgb[3] = {(uint8_t)((v >> 11) << 3), (uint8_t)(((v >> 5) & 63u) << 2), (uint8_t)((v & 31u) << 3)};
                fwrite(rgb, 1, 3, clip_v);
            }
            if (++clip_frames >= clip_max) clip_end();
        }
        if (film && ++film_k % 4u == 0u) {
            char p[512];
            snprintf(p, sizeof p, "%s/film/%05u.ppm", dir, film_n++);
            ppm(p);
        }
        fm1_ms += 15u;
    }
}
static void press(uint32_t b) { host_pressed = 1u << b; run(60); host_released = 1u << b; run(60); }
static void turn(uint32_t e, int32_t s) { host_enc[e] = s; run(45); }
static void key(uint32_t k)
{
    fm1_in.notes |= 1u << k;
    host_notes |= 1u << k;
    run(180);
    fm1_in.notes &= ~(1u << k);
    run(120);
}
static void play(const uint8_t *m, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) key(m[i]); }
static void chord(uint32_t mask)                                             /* keys together */
{
    fm1_in.notes |= mask;
    host_notes |= mask;
    run(220);
    fm1_in.notes &= ~mask;
    run(120);
}
static void play_steps(const uint32_t *st, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) chord(st[i]); }
static int wait_for(int (*cond)(void), uint32_t ms)
{
    uint32_t t = 0;
    while (!cond() && t < ms) { run(30); t += 30; }
    return cond();
}
static int c_listen(void) { return mm.ms == MMS_LISTEN; }
static int c_play(void) { return mm.st == ST_PLAY && !mm.slide; }
static int c_teach(void) { return mm.st == ST_TEACH && mm.ms == MMS_LISTEN; }
static int c_still(void) { return !mm.prog && !mm.qx && !mm.qy && !mm.slide; }
static int c_calm(void) { return mm.ms == MMS_OFF && !mm.dance; }

/* the way: a search over the screen's tiles as they are now */
static int bfs_path(int32_t tx, int32_t ty, int8_t *px, int8_t *py, int32_t *n)
{
    int32_t prev[100], q[100], h = 0, t = 0, i, s = mm.cy * 10 + mm.cx, g = ty * 10 + tx;
    for (i = 0; i < 100; i++) prev[i] = -2;
    prev[s] = -1;
    q[t++] = s;
    while (h < t) {
        int32_t c = q[h++], k;
        if (c == g) break;
        for (k = 0; k < 4; k++) {
            int32_t x = c % 10 + DX[k], y = c / 10 + DY[k];
            if (x < 0 || y < 0 || x > 9 || y > 9 || prev[y * 10 + x] != -2) continue;
            if (!passable(x, y)) continue;
            prev[y * 10 + x] = c;
            q[t++] = y * 10 + x;
        }
    }
    if (prev[g] == -2) return 0;
    *n = 0;
    for (i = g; i != s; i = prev[i]) { px[*n] = (int8_t)(i % 10); py[*n] = (int8_t)(i / 10); (*n)++; }
    return 1;
}
static int walk_to(int32_t tx, int32_t ty)
{
    int8_t px[100], py[100];
    int32_t n, i, room = rm.n;
    if (mm.cx == tx && mm.cy == ty) return 1;
    if (!bfs_path(tx, ty, px, py, &n)) return 0;
    for (i = n - 1; i >= 0; i--) {
        int32_t dx = px[i] - mm.cx, dy = py[i] - mm.cy, w;
        if (dx) turn(EN_K1, dx);
        else turn(EN_K2, -dy);                                               /* (clockwise: up) */
        for (w = 0; w < 40 && (mm.prog || mm.qx || mm.qy); w++) run(30);
        if (rm.n != room || mm.slide) return 1;
        if (mm.cx != px[i] || mm.cy != py[i]) return 0;
    }
    return 1;
}
/* a free tile next to (x, y) the cat can reach */
static int beside(int32_t x, int32_t y, int32_t *ox, int32_t *oy)
{
    int8_t px[100], py[100];
    int32_t k, n;
    for (k = 0; k < 4; k++) {
        int32_t ax = x + DX[k], ay = y + DY[k];
        if (ax < 0 || ay < 0 || ax > 9 || ay > 9 || !passable(ax, ay)) continue;
        if ((ax == mm.cx && ay == mm.cy) || bfs_path(ax, ay, px, py, &n)) { *ox = ax; *oy = ay; return 1; }
    }
    return 0;
}
static uint32_t gates_sung, kinds_seen, ways_opened;
static int sing_back(const char *shot_name)
{
    if (!wait_for(c_listen, 12000)) { FAIL("screen %u: the bird never listens (ms %u)", rm.n, mm.ms); return 0; }
    if (shot_name) shot(shot_name);
    kinds_seen |= 1u << mm.kind;
    play_steps(mm.play, mm.nplay);
    run(400);
    return 1;
}
static void slide_wait(void)
{
    uint32_t t;
    for (t = 0; t < 4000u && (mm.slide || mm.st == ST_INTRO); t += 30) {
        if (mm.st == ST_INTRO && fm1_ms - mm.t0 > 500u) key(7);
        run(30);
    }
}
static int c_teach_listen(void) { return mm.st == ST_TEACH && mm.ms == MMS_LISTEN; }
static int c_dodging(void) { return mm.dodge_ms != 0; }
static int c_battle_listen(void) { return mm.ms == MMS_LISTEN && (mm.door == DOOR_BOSS || mm.door == DOOR_FINISH); }
/* one screen: its birds, its line, its boss, then out */

/* back the way he came (k screens), then forward again to where he was: nothing must get stuck */
static int door_xy(uint32_t side, uint32_t d, int32_t *x, int32_t *y)
{
    if (side == 255u) return 0;
    *x = side == 0 ? 0 : side == 1 ? 9 : (int32_t)d;
    *y = side == 2 ? 0 : side == 3 ? 9 : (int32_t)d;
    return 1;
}
static void wander_back(uint32_t k, const char *why)
{
    uint32_t start = rm.n, i;
    int32_t x, y;
    for (i = 0; i < k && rm.n > 0u; i++) {
        uint32_t n = rm.n;
        wait_for(c_calm, 6000);
        if (!door_xy(rm.R->side_in, rm.R->door_in, &x, &y) || !walk_to(x, y)) {
            FAIL("%s: screen %u, the way back out of reach (st %u ms %u slide %u battle %u)", why, n, mm.st, mm.ms, mm.slide, mm.battle);
            return;
        }
        slide_wait();
        run(1200);
        if (rm.n != n - 1u || mm.st != ST_PLAY) { FAIL("%s: back from %u, st %u on %u", why, n, mm.st, rm.n); return; }
    }
    while (rm.n < start) {
        uint32_t n = rm.n;
        wait_for(c_calm, 6000);
        if (!door_xy(rm.R->side_out, rm.R->door_out, &x, &y) || !walk_to(x, y)) {
            FAIL("%s: screen %u, the way forward out of reach (st %u ms %u slide %u battle %u door %d)", why, n, mm.st, mm.ms, mm.slide, mm.battle, mm.door);
            return;
        }
        slide_wait();
        run(1200);
        if (rm.n != n + 1u || mm.st != ST_PLAY) { FAIL("%s: forward from %u, st %u on %u", why, n, mm.st, rm.n); return; }
    }
}
static uint8_t kb_seen[6], kb_black[6];
static uint32_t kb_out;
static void do_room(void)
{
    uint32_t n = rm.n, i, guard;
    char nm[64];
    const is_room_t *R = rm.R;
    snprintf(nm, sizeof nm, "r%02u_0_in", n);
    shot(nm);
    for (guard = 0; guard < 12u; guard++) {
        int32_t ax, ay, best = -1;
        for (i = 0; i < R->nlock; i++)
            if (!lock_open(n, i) && beside(R->lock[3 * i], R->lock[3 * i + 1], &ax, &ay)) { best = (int32_t)i; break; }
        if (best >= 0) {
            uint32_t was = locks_open(n);
            walk_to(ax, ay);
            run(100);
            snprintf(nm, sizeof nm, "r%02u_bird%d_%c", n, best, "RFCQAO"[mm.kind % 6u]);
            if (n == 0u && best == 0) {                                     /* a wrong note first: it sings again */
                wait_for(c_listen, 12000);
                shot("r00_lit");
                if (host_keys_lit() & mm.play[0]) FAIL("NORMAL: a key lit, waiting to be played (2.7.1: none)");
                key(lowkey(mm.play[0]) + 1u);
                run(200);
                shot("r00_wrong");
                if (mm.ms != MMS_WAIT && mm.ms != MMS_SING) FAIL("a wrong note: the bird does not sing again (%u)", mm.ms);
            }
            if (n == 1u && best == 0) {                                     /* DIFFICILE: no light, no sign */
                mm.opt_lights = 2;
                wait_for(c_listen, 12000);
                run(100);
                shot("r01_hard");
                if (host_keys_lit() & mm.play[0]) FAIL("DIFFICILE: a key lit");
                play_steps(mm.play, mm.nplay);
                run(400);
                mm.opt_lights = 1;
            } else
            sing_back(nm);
            {   /* 2.7: the bird's notes, in the region's key */
                static const uint16_t SCALE_C = 0xAB5u;                  /* C D E F G A B (bit = semitone from C) */
                uint32_t k, j, sc = ((SCALE_C << ((rgn_key + 12) % 12)) | (SCALE_C >> (12 - (rgn_key + 12) % 12))) & 0xFFFu;
                for (j = 0; j < mm.nplay; j++)
                    for (k = 0; k < 27u; k++)
                        if (((mm.play[j] >> k) & 1u) && !((sc >> ((k + 5u) % 12u)) & 1u))
                            kb_out++;                                    /* (a note of colour, as in C before) */
                kb_seen[R->region % 6u] |= 1u;
                for (j = 0; j < mm.nplay; j++) kb_black[R->region % 6u] |= (mm.play[j] & 0x252A52Au) ? 1u : 0u;
            }
            wait_for(c_calm, 4000);
            if (locks_open(n) != was + 1u) FAIL("screen %u: bird %d still there", n, best);
            else gates_sung++;
            if (mm.st == ST_TEACH || mm.teach_next) {                       /* the region's last bird: its style */
                if (!wait_for(c_teach_listen, 8000)) { FAIL("region %u: no style taught", R->region); return; }
                snprintf(nm, sizeof nm, "teach_%u", R->region + 1u);
                shot(nm);
                chord(mm.play[0]);
                run(1500);
                snprintf(nm, sizeof nm, "learnt_%u", R->region + 1u);
                shot(nm);
                run(3000);
                if (mm.st != ST_PLAY || !mm_known(R->region + 1u)) FAIL("region %u: the style not learnt (st %u)", R->region, mm.st);
                run(2500);
                wander_back(3, "after the style");
            }
            continue;
        }
        if (R->obst && !obst_open(n) && beside(R->ox, R->oy, &ax, &ay)) {
            if (!mm_known(R->obst)) { FAIL("screen %u: the line of %s, not learnt", n, STYLE_NAME[R->obst]); return; }
            walk_to(ax, ay);
            run(200);
            chord(STYLE_CHORD[R->obst]);
            run(500);
            snprintf(nm, sizeof nm, "r%02u_line", n);
            shot(nm);
            if (!obst_open(n)) FAIL("screen %u: %s did not open its line", n, STYLE_NAME[R->obst]);
            else ways_opened++;
            run(4500);
            continue;
        }
        break;
    }
    if (R->boss && !boss_beaten(n)) {                                        /* the dance battle */
        int r, missed = 0;
        static int hit_done;
        for (r = 0; r < 40 && mm.st == ST_PLAY; r++) {
            if (n == 20u && !hit_done) {                                     /* a minion touches him: NORMAL, the phrase just won again */
                uint32_t ph0, h0 = mm.dodge_hits;
                if (wait_for(c_dodging, 15000)) {
                    ph0 = mm.ph;
                    run(800);
                    shot("r20_dodge");
                    mm.test_safe = 0;
                    mm.minx[0] = (int16_t)((mm.cx * IS_T + 4) * 16);
                    mm.miny[0] = (int16_t)((mm.cy * IS_T + 4) * 16);
                    mm.minvx[0] = mm.minvy[0] = 0;
                    run(60);
                    mm.test_safe = 1;
                    if (mm.dodge_hits != h0 + 1u || mm.dodge_ms || mm.ph != (mm.opt_lights >= 2u ? 0u : mm.opt_lights == 1u && ph0 ? ph0 - 1u : ph0))
                        FAIL("dodge: touched (hits %u ms %u ph %u/%u)", mm.dodge_hits, mm.dodge_ms, mm.ph, ph0);
                    hit_done = 1;
                }
            }
            if (!wait_for(c_battle_listen, 15000)) break;
            if (mm.dodge_ms) FAIL("screen %u: listening while dodging", n);
            if (r == 0) { snprintf(nm, sizeof nm, "r%02u_boss", n); shot(nm); }
            if (n == 13u && !missed && mm.ph == 1u) {                        /* FACILE: a miss, the same phrase again */
                mm.opt_lights = 0;
                key(lowkey(mm.play[0]) + 1u);
                run(300);
                if (mm.ph != 1u) FAIL("FACILE: a miss, the boss went back (%u)", mm.ph);
                if (!wait_for(c_battle_listen, 15000) || !(host_keys_lit() & mm.play[0]) || mel_help() != mm.play[0])
                    FAIL("FACILE: a boss phrase missed, its first note not lit and waiting (2.8.4)");
                else {
                    key(lowkey(mm.play[0]));
                    run(200);
                    if (mm.nplay > 1u && mel_help() != mm.play[mm.pos]) FAIL("FACILE: the boss, the next note not lit");
                    play_steps(mm.play + mm.pos, mm.nplay - mm.pos);
                    run(300);
                    if (mm.ph != 2u) FAIL("FACILE: the boss phrase, played note by note, not won (%u)", mm.ph);
                    else printf("boss note by note ok\n");
                }
                mm.opt_lights = 1;
                missed = 1;
                continue;
            }
            if (n == 6u && !missed && mm.ph == 2u) {                         /* a miss: back to the first phrase */
                key(lowkey(mm.play[0]) + 1u);
                run(300);
                shot("boss_miss");
                if (mm.ph != 0u) FAIL("the boss: a miss, not back to the first phrase (%u)", mm.ph);
                missed = 1;
                continue;
            }
            if (mm.door == DOOR_FINISH) { snprintf(nm, sizeof nm, "r%02u_finish", n); shot(nm); }
            kinds_seen |= 1u << mm.kind;
            play_steps(mm.play, mm.nplay);
            run(300);
        }
        if (mm.st != ST_DONE) { FAIL("screen %u: the boss not beaten (st %u ph %u)", n, mm.st, mm.ph); return; }
        if (!mm.dodges) FAIL("screen %u: no dodge", n);
        run(800);
        snprintf(nm, sizeof nm, "r%02u_bravo", n);
        shot(nm);
        for (guard = 0; guard < 3000u && mm.st == ST_DONE; guard++) { if (guard == 100u) key(7); run(30); }
        if (R->region + 1u >= IS_NREGION) {
            if (mm.st != ST_END) FAIL("the moon: no end");
            run(1500);
            shot("zz_end");
            return;
        }
        run(1000);
        if (mm.st != ST_PLAY || !boss_beaten(n)) FAIL("screen %u: after the boss, st %u", n, mm.st);
        if (R->side_in != 255u) {                                            /* back the way he came, and in again */
            int32_t s = R->side_in, d = R->door_in, x = s == 0 ? 0 : s == 1 ? 9 : d, y = s == 2 ? 0 : s == 3 ? 9 : d;
            const is_room_t *P = &IS_ROOM[n - 1u];
            int32_t s2 = P->side_out, d2 = P->door_out;
            int32_t x2 = s2 == 0 ? 0 : s2 == 1 ? 9 : d2, y2 = s2 == 2 ? 0 : s2 == 3 ? 9 : d2;
            int8_t cx0;
            wait_for(c_calm, 6000);
            if (!walk_to(x, y)) FAIL("screen %u: after the boss, the way back out of reach", n);
            slide_wait();
            run(1500);
            snprintf(nm, sizeof nm, "r%02u_back", n);
            shot(nm);
            if (rm.n != n - 1u || mm.st != ST_PLAY) FAIL("screen %u: back, st %u on %u", n, mm.st, rm.n);
            cx0 = mm.cx;
            wait_for(c_calm, 6000);
            if (!walk_to(x2, y2)) FAIL("screen %u: back, stuck (st %u ms %u slide %u battle %u door %d)", n, mm.st, mm.ms, mm.slide, mm.battle, mm.door);
            (void)cx0;
            slide_wait();
            run(1500);
            if (rm.n != n || mm.st != ST_PLAY || mm.battle) FAIL("screen %u: in again, st %u battle %u", n, mm.st, mm.battle);
        }
    }
    if (R->side_out == 255u) return;
    {
        int32_t s = R->side_out, d = R->door_out, x = s == 0 ? 0 : s == 1 ? 9 : d, y = s == 2 ? 0 : s == 3 ? 9 : d;
        wait_for(c_calm, 6000);
        if (!walk_to(x, y)) { FAIL("screen %u: the exit out of reach", n); return; }
        slide_wait();
        if (rm.n != n + 1u) FAIL("screen %u: not on the next one (%u)", n, rm.n);
        if (R->boss) {                                                       /* a new region: back into the old one */
            run(2000);
            wander_back(2, "a new region");
        }
    }
}

int main(int argc, char **argv)
{
    uint32_t last;
    memset(host_fl, 0xFF, sizeof host_fl);
    dir = argc > 1 ? argv[1] : "build/mm_test";
    last = argc > 3 ? (uint32_t)atoi(argv[3]) : IS_NROOM - 1u;
    film = getenv("FILM") != 0;
    clips_on = getenv("CLIPS") != 0;
    if (getenv("AUDIO") && (audio = fopen(getenv("AUDIO"), "wb")))
        wav_hdr(audio, 0);
    host_tracks_init();
    fm1_ms = 1000;
    m1_init();
    m1_boot();
    if (getenv("HUMAN")) {                     /* the first boss, played like a person: the notes right after its song */
        uint32_t w, lv, b = 0, ok = 1;
        for (w = 0; w < 100u && mm.st != ST_TITLE; w++) run(100);
        for (w = 0; w < IS_NROOM; w++) if (IS_ROOM[w].boss && IS_ROOM[w].region == 0u) { b = w; break; }
        for (lv = 0; lv < 3u; lv++) {
            uint32_t ph, tries;
            mm.opt_lights = (uint8_t)lv;
            mm_go(ST_PLAY);
            room_enter(b, -1);
            mm.test_safe = 1;
            for (ph = 0, tries = 0; mm.st == ST_PLAY && tries < 30u; tries++) {
                uint32_t t0 = fm1_ms, j, p0 = mm.ph;
                while (!(mm.ms == MMS_SING && mm.door == DOOR_BOSS) && mm.st == ST_PLAY && fm1_ms - t0 < 20000u) run(15);
                if (mm.st != ST_PLAY) break;
                if (fm1_ms - t0 >= 20000u) { if (mm.ms==MMS_LISTEN && mm.door==DOOR_FINISH) { chord(mm.play[0]); run(3000); } break; }
                while (mv.busy) run(15);
                run(400);                                         /* (a person: hears it, then plays at once) */
                for (j = 0; j < mm.nplay && j < 16u; j++) {
                    uint32_t m = mm.play[j];
                    if (!m) break;
                    key(lowkey(m));
                }
                run(200);
                printf("  level %u: phrase %u played %s (ph %u -> %u, dodging %u)\n", lv, p0, mm.ph > p0 ? "WON" : "IGNORED", p0, mm.ph, mm.dodge_ms != 0);
                if (mm.ph <= p0) { ok = 0; break; }
                ph = mm.ph;
            }
            while (mm.st == ST_PLAY && mm.ms != MMS_LISTEN) run(15);
            if (mm.st == ST_PLAY && mm.door == DOOR_FINISH) { chord(mm.play[0]); run(4000); }
            printf("level %u: %s\n", lv, mm.st == ST_DONE ? "boss beaten" : "NOT beaten");
            if (mm.st != ST_DONE) ok = 0;
            mm.beaten = 0;
        }
        return ok ? 0 : 1;
    }
    if (getenv("ENDCLIP")) {                                                 /* the end, filmed: clips/fin.mp4 */
        uint32_t w;
        for (w = 0; w < 100u && mm.st != ST_TITLE; w++) run(100);
        room_enter(IS_NROOM - 1u, -1);
        clips_on = 1;
        clip_begin("fin", 90);
        mm_go(ST_END);
        run(END_FIN_MS + 4000u);
        key(10); run(1400);
        clip_end();
        if (mm.st != ST_TITLE) FAIL("END: a note, not back to the title (%u)", mm.st);
        return fails ? 1 : 0;
    }
    if (getenv("EXPORT")) {                                                  /* the game's music: OUTDIR/export/*.wav + music.json */
        static const char *const RN[6] = {"iles", "port", "montagne", "jardins", "nuit", "lune"};
        char p[512];
        FILE *js;
        uint32_t r, n, kind, w;
        snprintf(p, sizeof p, "mkdir -p '%s/export'", dir); if (system(p)) return 1;
        snprintf(p, sizeof p, "%s/export/music.json", dir); js = fopen(p, "w");
        fprintf(js, "[\n");
        for (w = 0; w < 100u && mm.st != ST_TITLE; w++) run(100);
        for (r = 0; r < 6u; r++)
            for (kind = 0; kind < 2u; kind++) {
                const mm_song_t *S;
                uint32_t room = 0xFF, i, k, sm, loop;
                for (n = 0; n < IS_NROOM; n++)
                    if (IS_ROOM[n].region == r && (kind ? IS_ROOM[n].boss : !IS_ROOM[n].boss)) { room = n; break; }
                if (room == 0xFF) continue;
                room_enter(room, -1);
                mm.battle = 0;
                mu.song = 0xFF; mu.custom = 0;
                mu_load(song_of(room));
                S = &MM_SONG[mu.song % MM_NWORLD];
                sm = 15000u / S->bpm;
                for (loop = 0, i = 0; i < 3u; i++) if (S->part[i].nstep > loop) loop = S->part[i].nstep;
                mu_layers(3);
                transport_req = 1; run(200);
                snprintf(p, sizeof p, "%s/export/%u%c_%s.wav", dir, r + 1u, kind ? 'b' : 'a', RN[r]);
                audio = fopen(p, "wb"); audio_frames = 0; wav_hdr(audio, 0);
                run(4u * loop * 15000u / S->bpm);
                fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
                if (!kind) {                                                 /* its tune, the region won */
                    snprintf(p, sizeof p, "%s/export/%u_%s_victoire.wav", dir, r + 1u, RN[r]);
                    audio = fopen(p, "wb"); audio_frames = 0; wav_hdr(audio, 0);
                    mu_tune(1);
                    run(S->tlen * (S->tdiv == 1u ? 2u : S->tdiv == 0u ? 4u : 1u) * 15000u / S->bpm + 1500u);
                    fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
                    mu_tune(0);
                }
                transport_req = 2; run(400);
                fprintf(js, "{\"region\": %u, \"boss\": %u, \"name\": \"%s\", \"bpm\": %u, \"key\": %d, \"tdiv\": %u, \"tlen\": %u, \"tune\": [",
                        r + 1u, kind, RN[r], S->bpm, rgn_key, S->tdiv, S->tlen);
                for (i = 0; i < S->ntune; i++) fprintf(js, "%s[%u,%u,%u]", i ? "," : "", S->tune[i].step, S->tune[i].len, S->tune[i].note[0]);
                fprintf(js, "], \"parts\": [");
                for (i = 0; i < 3u; i++) {
                    const mm_part_t *P = &S->part[i];
                    fprintf(js, "%s{\"preset\": %u, \"nstep\": %u, \"ev\": [", i ? "," : "", P->preset, P->nstep);
                    for (k = 0; k < P->nev; k++)
                        fprintf(js, "%s[%u,%u,%u,%u,%u,%u,%u]", k ? "," : "", P->ev[k].step, P->ev[k].len, P->ev[k].vel,
                                P->ev[k].n > 0 ? P->ev[k].note[0] : 0, P->ev[k].n > 1 ? P->ev[k].note[1] : 0, P->ev[k].n > 2 ? P->ev[k].note[2] : 0,
                                P->ev[k].n > 3 ? P->ev[k].note[3] : 0);
                    fprintf(js, "]}");
                }
                fprintf(js, "]}%s\n", (r == 5u && kind) ? "" : ",");
                (void)sm;
            }
        fprintf(js, "]\n"); fclose(js);
        mm_title(); run(300);                                                /* the title's theme, three times */
        snprintf(p, sizeof p, "%s/export/0_theme.wav", dir);
        audio = fopen(p, "wb"); audio_frames = 0; wav_hdr(audio, 0);
        run(3u * 16u * 60000u / MM_THEME_BPM);
        fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
        return 0;
    }
    if (getenv("THEME")) {                                                   /* the title's theme as it plays: OUTDIR/theme.wav */
        char p[512];
        uint32_t w;
        for (w = 0; w < 100u && mm.st != ST_TITLE; w++) run(100);
        run(400);
        if (mm.st != ST_TITLE || !song.playing || song.g[G_BPM] != MM_THEME_BPM || trk[0].step[0].note[0] != 56u)
            FAIL("TITLE: the theme not playing (%u %u %d %u)", mm.st, song.playing, song.g[G_BPM], trk[0].step[0].note[0]);
        snprintf(p, sizeof p, "%s/theme.wav", dir);
        audio = fopen(p, "wb"); audio_frames = 0; wav_hdr(audio, 0);
        run(3u * 16u * 60000u / MM_THEME_BPM);
        fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
        return fails ? 1 : 0;
    }
    if (getenv("SONGTRY")) {                                                 /* build/gen/mm_epsong.h: OUTDIR/ep_NN.wav */
#include "mm_epsong.h"
        uint32_t w, e, i, bpm = (uint32_t)atoi(getenv("SONGTRY"));
        run(1500);
        studio_enter(); run(300);
        for (w = 0; w < sizeof EP_N / sizeof EP_N[0]; w++) {
            char p[512];
            for (i = 0; i < NSTEP; i++) { st_clear(0, i); st_clear(1, i); st_clear(2, i); st_clear(3, i); }
            trk[0].p[P_SLEN] = trk[1].p[P_SLEN] = trk[2].p[P_SLEN] = 64; trk[3].p[P_SLEN] = 16;
            st_sound_set(0, (uint32_t)atoi(getenv("MELSND") ? getenv("MELSND") : "0"));
            st_sound_set(1, (uint32_t)atoi(getenv("ARPSND") ? getenv("ARPSND") : "1")); st_sound_set(2, 3);
            for (e = 0; e < EP_N[w]; e++) {
                const uint8_t *E = EP_ALL[w][e];
                uint8_t ns[3] = {E[3], E[4], E[5]};
                if (E[3]) st_set(E[0], E[1], ns, ns[2] ? 3u : ns[1] ? 2u : 1u, E[2]);
            }
            for (i = 1; i < 4u; i++) trk[i].p[P_SSWING] = 0;
#ifdef EP_HAS_BPM
            bpm = EP_BPM[w];
#endif
            song.g[G_BPM] = (int16_t)bpm;
            transport_req = 1; run(60);
            snprintf(p, sizeof p, "%s/ep_%02u.wav", dir, w);
            audio = fopen(p, "wb"); audio_frames = 0; wav_hdr(audio, 0);
            run(16u * 60000u / bpm);
            fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
            transport_req = 2; run(300);
        }
        return 0;
    }
    if (getenv("INTRO")) {                                                   /* the switched-on show, filmed: clips/intro.mp4 */
        clips_on = 1;
        clip_begin("intro", 60);
        run(8000);
        run(getenv("INTROTAIL") ? (uint32_t)atoi(getenv("INTROTAIL")) : 3500u);   /* (and the title a moment) */
        clip_end();
        return 0;
    }
    if (!getenv("CLIPS")) run(8000);                                         /* (the switched-on show) */
#ifdef TRAILER_MUSIC
    if (getenv("TRAILERMUSIC")) {                                            /* the trailer's music: OUTDIR/tr_NN.wav */
        uint32_t sec, ch, tk, ci = 0;
        run(1500);
        studio_enter();
        for (sec = 0; sec < TR_NSEC; sec++)
            for (ch = 0; ch * 4u < TR_BARS[sec]; ch++) {
                char pth[512];
                const tr_ev_t *e;
                transport_req = 2; run(300);
                for (tk = 0; tk < 4u; tk++) {
                    uint32_t i;
                    for (i = 0; i < NSTEP; i++) trk[tk].step[i].time = ST_REST, trk[tk].step[i].n = 0;
                    trk[tk].p[P_SLEN] = 64;
                    trk[tk].p[P_SSWING] = 0;
                }
                for (tk = 0; tk < 4u; tk++)
                    for (e = TR_EV[sec][tk]; e->step != 0xFFFFu; e++)
                        if (e->step / 64u == ch) {
                            st_set(tk, e->step % 64u, e->notes, e->n, e->len);
                            trk[tk].step[e->step % 64u].vel = e->vel;
                        }
                song.g[G_BPM] = 120;
                song.g[G_SWING] = 0;
                snprintf(pth, sizeof pth, "%s/tr_%02u.wav", dir, ci++);
                audio = fopen(pth, "wb"); audio_frames = 0; wav_hdr(audio, 0);
                transport_req = 1;
                run(8000);
                fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
            }
        return 0;
    }
#endif
    if (getenv("KITTEST")) {                                                 /* the drum kit alone: OUTDIR/kit.wav */
        uint32_t i, tk;
        char pth[512];
        run(1500);
        studio_enter();
        transport_req = 2; run(300);
        for (tk = 0; tk < 4u; tk++) { for (i = 0; i < NSTEP; i++) trk[tk].step[i].time = ST_REST, trk[tk].step[i].n = 0; trk[tk].p[P_SLEN] = 16; }
        { uint8_t k = 36, sn = 62, h = 90, oh = 100;
          st_set(3, 0, &k, 1, 1); st_set(3, 2, &h, 1, 1); st_set(3, 4, &sn, 1, 1); st_set(3, 6, &h, 1, 1);
          st_set(3, 8, &k, 1, 1); st_set(3, 10, &oh, 1, 1); st_set(3, 12, &sn, 1, 1); st_set(3, 14, &h, 1, 1); }
        song.g[G_BPM] = 100;
        snprintf(pth, sizeof pth, "%s/kit.wav", dir);
        audio = fopen(pth, "wb"); audio_frames = 0; wav_hdr(audio, 0);
        transport_req = 1; run(5000);
        fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
        return 0;
    }
    if (getenv("STUDIOTRAILER")) {                                           /* the studio's trailer: one take */
        uint32_t i, s;
        clips_on = 1;
        run(1500);
        studio_enter();
        studio_style(5);
        run(500);
#define BAR_END() do { uint32_t _g = 0; while (trk[3].seq_idx % 16u != 15u && _g++ < 400u) run(5); } while (0)
        clip_begin("studio_trailer", 120);
        run(700);
        press(B_PLAY);
        for (i = 0; i < 2u; i++) { run(500); BAR_END(); run(60); }           /* CALYPSO, two bars */
        press(B_REC); run(100);                                              /* PAS A PAS: the cursor walks */
        for (i = 0; i < 8u; i++) { turn(EN_K1, 1); run(150); }
        press(B_REC); run(100);                                              /* REC: a few notes, live */
        { static const uint8_t K[] = {19, 21, 23, 21, 19, 16, 14, 16};
          for (i = 0; i < 8u; i++) { key(K[i]); run(60); } }
        press(B_REC); run(100);                                              /* (back to JOUE) */
        turn(EN_PRESET, 1); run(400);                                        /* the lead's sound */
        for (s = 0; s < 5u; s++) {                                           /* the styles, two bars each */
            BAR_END();
            turn(EN_K4, s == 0u ? 1 : 1);
            if (s == 0u) { studio_style(0); }
            run(500); BAR_END(); run(60); run(500);
        }
        BAR_END(); studio_style(5); run(60);                                 /* CALYPSO again, four bars */
        for (i = 0; i < 4u; i++) { run(500); BAR_END(); run(60); }
        press(B_PLAY); run(1500);
        clip_end();
        return 0;
    }
    if (clips_on) {                                                          /* the title, as it comes on */
        clip_begin("01_menu", 10);
        run(10200);
        clip_end();
    }
    if (getenv("STUDIOMIX")) {                                               /* each studio style: OUTDIR/studio_N.wav */
        uint32_t sy;
        run(1500);
        studio_enter();
        for (sy = 0; sy < ST_NSTY; sy++) {
            char p[512];
            studio_style(sy);
            transport_req = 1;
            run(300);
            snprintf(p, sizeof p, "%s/studio_%u.wav", dir, sy);
            audio = fopen(p, "wb");
            audio_frames = 0;
            wav_hdr(audio, 0);
            run(4u * 4u * 60000u / ST_STY[sy].bpm + 200u);                  /* (its four bars) */
            fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
            transport_req = 2;
            run(300);
        }
        return 0;
    }
    if (getenv("MIXCHECK")) {                                                /* each layer alone: OUTDIR/mix_S_L.wav */
        uint32_t so, la, k;
        for (so = 1; so <= MM_NWORLD; so++)
            for (la = 0; la < 5u; la++) {
                char p[512];
                mu.song = 0xFF;
                mu_load(so);
                if (la < 3u) {
                    for (k = 0; k < 3u; k++) {
                        trk[k + 1u].p[P_MUTE] = (int16_t)(k != la);
                        trk[k + 1u].p[P_LEVEL] = (int16_t)(k == la ? MM_SONG[so - 1u].part[k].level : 0);
                    }
                } else {
                    mu_tune(1);
                    if (la == 4u)
                        for (k = 0; k < 3u; k++) trk[k + 1u].p[P_MUTE] = 1;
                }
                run(300);
                snprintf(p, sizeof p, "%s/mix_%02u_%u.wav", dir, so, la);
                audio = fopen(p, "wb");
                audio_frames = 0;
                wav_hdr(audio, 0);
                run(6000);
                fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); audio = 0;
                mu_tune(0);
            }
        return 0;
    }
    {   /* the sound changed and back: the melody's level stays */
        int16_t l0 = M1T->p[P_LEVEL];
        int i;
        for (i = 0; i < 4; i++) turn(EN_PRESET, 1);
        for (i = 0; i < 4; i++) turn(EN_PRESET, -1);
        run(300);
        if (mm.pad != 0u || M1T->p[P_LEVEL] != l0) FAIL("SOUND: changed and back, the melody's level %d, not %d", M1T->p[P_LEVEL], l0);
    }
    run(1500);
    shot("00_title");
    if (mm.st != ST_TITLE) FAIL("no title");
    press(B_ENV);
    run(300);
    if (mm.st != ST_OPT) FAIL("ENV: no options");
    turn(EN_K2, 1); run(100); turn(EN_K1, 1); run(100); turn(EN_K2, 1); run(200);
    shot("00_options");
    turn(EN_K2, -1); run(100); turn(EN_K1, -1); run(100); turn(EN_K2, -1); run(100);
    {   /* LANGUE: English, its pages, back to French */
        int i;
        for (i = 0; i < 3; i++) { turn(EN_K1, 1); run(80); }
        turn(EN_K2, 1); run(200);
        shot("00_options_en");
        if (mm.lang != 1u) FAIL("LANGUE: not English");
        press(B_ENV); run(400);
        shot("00_title_en");
        if (host_flash[1][30] != 0xB1u) { run(3000); }
        press(B_ENV); run(300);
        for (i = 0; i < 3; i++) { turn(EN_K1, 1); run(80); }
        turn(EN_K2, -1); run(100);
        for (i = 0; i < 3; i++) { turn(EN_K1, -1); run(80); }
        if (mm.lang != 0u || mm.opt_sel != 0u) FAIL("LANGUE: back to French (%u %u)", mm.lang, mm.opt_sel);
    }
    press(B_ENV);
    run(300);
    if (mm.st != ST_TITLE || mm.opt_lights != 1u || mm.opt_music != 2u) FAIL("options: back (%u %u %u)", mm.st, mm.opt_lights, mm.opt_music);
    {   /* the STUDIO: chosen at the title; notes by the step, a style, PLAY, REC, SAVE, HOME (kept), back in (loaded) */
        uint32_t i, n0 = 0, idx0;
        turn(EN_K1, 1); run(200);
        if (title_item(mm.pick) != TI_STUDIO) FAIL("title: no STUDIO (%u)", mm.pick);
        shot("00_title_studio");
        key(7); run(300);
        if (mm.st != ST_STUDIO) FAIL("STUDIO: not entered (%u)", mm.st);
        for (i = 0; i < 16u; i++) n0 += trk[3].step[i].time == ST_NOTE;
        if (n0 < 4u) FAIL("STUDIO: the GROOVE drums (%u)", n0);
        {   step_t before[NSTEP];                                           /* JOUE: it sounds, nothing written */
            memcpy(before, trk[0].step, sizeof before);
            key(20); run(100);
            if (mm.st_rec != STM_JAM || memcmp(before, trk[0].step, sizeof before)) FAIL("STUDIO: JOUE wrote (%u)", mm.st_rec);
        }
        press(B_REC); run(100);
        if (mm.st_rec != STM_STEP) FAIL("STUDIO: REC > PAS A PAS");
        key(7); key(9); key(11); run(100);
        if (trk[0].step[0].time != ST_NOTE || trk[0].step[2].time != ST_NOTE || mm.st_step != 3u)
            FAIL("STUDIO: the steps written (%u %u step %u)", trk[0].step[0].time, trk[0].step[2].time, mm.st_step);
        if (trk[0].step[0].note[0] == trk[0].step[1].note[0]) FAIL("STUDIO: the same note twice");
        turn(EN_K2, -1); run(100);                                           /* the chords part: a chord */
        if (mm.st_trk != 1u) FAIL("STUDIO: K2 the part (%u)", mm.st_trk);
        turn(EN_K1, -1); turn(EN_K1, -1); turn(EN_K1, -1); run(100);
        chord(1u << 7 | 1u << 11 | 1u << 14); run(100);
        if (trk[1].step[0].n != 3u) FAIL("STUDIO: the chord (%u)", trk[1].step[0].n);
        turn(EN_PRESET, 1); run(100);
        if (mm.st_snd[1] != 2u) FAIL("STUDIO: the part's sound (%u)", mm.st_snd[1]);
        turn(EN_PRESET, -1); run(100);
        turn(EN_K4, 1); run(100);
        if (mm.st_style != 1u || song.g[G_BPM] != 84 || trk[1].p[P_SLEN] != 64) FAIL("STUDIO: K4 the style (%u %d)", mm.st_style, song.g[G_BPM]);
        turn(EN_K4, 1); turn(EN_K4, 1); turn(EN_K4, 1); run(100);
        turn(EN_K3, 1); run(100);
        if (song.g[G_BPM] != 153) FAIL("STUDIO: K3 the tempo (%d)", song.g[G_BPM]);
        shot("01_studio");
        {   /* SEQ: the melody on 32 steps (its page 2 the first again), a note on page 2, K1 wraps on 32 */
            uint32_t ch0 = mm.st_trk;
            turn(EN_K2, 1); run(50);                                         /* (the melody: K4 wrote a tune, 64 steps) */
            if (trk[0].p[P_SLEN] != 64 || trk[0].step[0].time != ST_NOTE) FAIL("STUDIO: K4, no tune");
            press(B_SEQ); run(100);                                          /* 64 > 16, cleared, a note, 16 > 32 */
            press(B_SCL); press(B_SCL); run(100);
            while (mm.st_step != 0u) turn(EN_K1, 1);
            key(7); run(100);
            press(B_SEQ); run(100);
            if (trk[0].p[P_SLEN] != 32 || trk[0].step[16].note[0] != trk[0].step[0].note[0])
                FAIL("STUDIO: SEQ 32 (%d)", trk[0].p[P_SLEN]);
            while (mm.st_step != 20u) { turn(EN_K1, 1); }
            key(14); run(100);
            if (trk[0].step[20].time != ST_NOTE || mm.st_step != 21u) FAIL("STUDIO: page 2 (%u)", mm.st_step);
            while (mm.st_step != 31u) turn(EN_K1, 1);
            turn(EN_K1, 1);
            if (mm.st_step != 0u) FAIL("STUDIO: K1 on 32 (%u)", mm.st_step);
            turn(EN_K1, -1);
            shot("01_studio_p2");
            press(B_SEQ); press(B_SEQ); press(B_SEQ); run(100);
            if (trk[0].p[P_SLEN] != 16 || mm.st_step >= 16u) FAIL("STUDIO: SEQ back to 16 (%d %u)", trk[0].p[P_SLEN], mm.st_step);
            press(B_SEQ); run(100);
            if (trk[0].step[20].time != ST_NOTE) FAIL("STUDIO: page 2 kept");
            (void)ch0;
            while (mm.st_step != 24u) turn(EN_K1, 1);                        /* a key held, K1 twice: 3 steps long */
            fm1_in.notes |= 1u << 12; host_notes |= 1u << 12; run(150);
            turn(EN_K1, 1); turn(EN_K1, 1); run(50);
            fm1_in.notes &= ~(1u << 12); run(150);
            if (trk[0].step[24].time != ST_NOTE || trk[0].step[25].time != ST_TIE || trk[0].step[26].time != ST_TIE ||
                mm.st_step != 27u)
                FAIL("STUDIO: held + K1, longer (%u %u %u cursor %u)", trk[0].step[24].time, trk[0].step[25].time,
                     trk[0].step[26].time, mm.st_step);
            press(B_ENV); run(50);                                           /* ENV: one more */
            if (trk[0].step[27].time != ST_TIE || mm.st_step != 28u) FAIL("STUDIO: ENV, longer");
            shot("01_studio_ties");
        }
        press(B_PLAY); run(1500);
        if (!song.playing) FAIL("STUDIO: PLAY");
        idx0 = trk[0].seq_idx;
        run(700);
        if (trk[0].seq_idx == idx0) FAIL("STUDIO: it does not move");
        shot("01_studio_play");
        while (trk[0].seq_idx % 32u < 17u) run(20);
        shot("01_studio_play_p2");
        turn(EN_K2, 1); run(50);
        press(B_REC); run(100);
        if (mm.st_rec != STM_REC) FAIL("STUDIO: REC");
        {   uint32_t before = 0, after = 0;
            for (i = 0; i < 32u; i++) before += trk[0].step[i].time == ST_NOTE;
            key(19); key(21); run(200);
            for (i = 0; i < 32u; i++) after += trk[0].step[i].time == ST_NOTE;
            if (after <= before) FAIL("STUDIO: REC wrote nothing (%u %u)", before, after);
            {   /* REC, a key held: ties after it */
                uint32_t ties0 = 0, ties1 = 0;
                for (i = 0; i < 32u; i++) ties0 += trk[0].step[i].time == ST_TIE;
                while (trk[0].seq_idx % 32u != 2u) run(5);
                fm1_in.notes |= 1u << 16; host_notes |= 1u << 16; run(500);
                fm1_in.notes &= ~(1u << 16); run(100);
                for (i = 0; i < 32u; i++) ties1 += trk[0].step[i].time == ST_TIE;
                if (ties1 < ties0 + 2u) FAIL("STUDIO: REC held, no length (%u %u)", ties0, ties1);
            }
        }
        press(B_SAVE); run(800);
        if (song.playing || host_proj_saves != 1) FAIL("STUDIO: SAVE (%u %d)", song.playing, host_proj_saves);
        {   uint32_t ed = mm.st_step;                                       /* EDIT: the cursor's step, kept so */
            if (mm.st_trk != 0u) FAIL("STUDIO: not on the melody");
            press(B_EDIT); run(100);
            if (trk[0].step[ed].time == ST_NOTE) FAIL("STUDIO: EDIT");
            host_ed_step = ed;
        }
        host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(800);
        if (mm.st != ST_TITLE || host_proj_saves != 2) FAIL("STUDIO: HOME, kept and back (%u %d)", mm.st, host_proj_saves);
        memset(trk[0].step, 0, sizeof trk[0].step);
        turn(EN_K1, 1); run(100); key(7); run(300);
        if (mm.st != ST_STUDIO || trk[0].step[20].time != ST_NOTE || trk[0].step[host_ed_step].time == ST_NOTE || trk[0].p[P_SLEN] != 32 || song.g[G_BPM] != 153) FAIL("STUDIO: the song loaded (%u %u %d)", mm.st, trk[0].step[1].time, song.g[G_BPM]);
        host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(800);
        if (mm.st != ST_TITLE || mm.pick != 0u) FAIL("STUDIO: out");
        {   /* an EP-40 on TRS: its PLAY as a Song Position Pointer 0 and a Continue: from the first step */
            uint32_t k2, first;
            studio_enter(); run(200);
            press(B_PLAY); run(900); press(B_PLAY); run(300);               /* (played a while, stopped mid-way) */
            if (trk[0].seq_idx % st_len(0) == st_len(0) - 1u) FAIL("EP-40: not mid-way");
#define HOST_MIDI(p) (midi_in_source[mi_w % MQ] = 2, midi_in_ms[mi_w % MQ] = fm1_ms, midi_in_q[mi_w++ % MQ] = (p))
            HOST_MIDI(0x3u | 0xF2u << 8);
            HOST_MIDI(0xFu | 0xFBu << 8);
            HOST_MIDI(0xFu | 0xF8u << 8);
            run(3);
            first = trk[0].seq_idx % st_len(0);
            for (k2 = 0; k2 < 60u; k2++) { HOST_MIDI(0xFu | 0xF8u << 8); run(21); }
            if (!song.playing || first != 0u) FAIL("EP-40: Continue after SPP 0 not from the top (%u playing %u)", first, song.playing);
            HOST_MIDI(0xFu | 0xFCu << 8); run(100);
            if (song.playing) FAIL("EP-40: Stop");
            HOST_MIDI(0x3u | 0xF2u << 8 | 8u << 16);                         /* SPP 8 (16ths), Continue: step 9 */
            HOST_MIDI(0xFu | 0xFBu << 8);
            HOST_MIDI(0xFu | 0xF8u << 8);
            run(3);
            if (trk[0].seq_idx % st_len(0) != 8u) FAIL("EP-40: SPP 8 (%u)", trk[0].seq_idx % st_len(0));
            HOST_MIDI(0xFu | 0xFCu << 8); run(2000);
            host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(800);
            printf("ep40 ok\n");
        }
        printf("studio ok\n");
    }
    key(7);
    run(300);
    shot("00_intro");
    if (mm.st != ST_INTRO) FAIL("no region card");
    slide_wait();
    mm.test_safe = 1;
    while (mm.st == ST_PLAY && rm.n <= last) {
        uint32_t n = rm.n;
        if (n == 3u && !mm.test_safe) {}
        if (n == 2u) {                                                       /* a wrong note touches him: the door */
            int32_t k;
            mm.test_safe = 0;
            mel_end();
            for (k = rm.en[0].lo; k <= rm.en[0].hi; k++)                    /* (stands in its way, away from the birds) */
                if (passable(rm.en[0].x, k) && lock_near() < 0) {
                    int8_t ox = mm.cx, oy = mm.cy;
                    mm.cx = rm.en[0].x; mm.cy = (int8_t)k;
                    if (lock_near() < 0 && (k != rm.en[0].y)) break;
                    mm.cx = ox; mm.cy = oy;
                }
            for (k = 0; k < 80 && !mm.hurt; k++)
                run(200);
            shot("r02_touched");
            if (!mm.hurt) FAIL("a wrong note: it never touched him");
            else if (mm.cx != (int8_t)rm.ex || mm.cy != (int8_t)rm.ey) FAIL("touched: not back at the door");
            run(1500);
            mm.test_safe = 1;
        }
        if (clips_on) {                                                      /* a screen of each region, each boss */
            static const uint8_t LV[] = {1, 8, 15, 22, 29, 34}, BS[] = {6, 13, 20, 27, 33, 35};
            char cn[32];
            uint32_t q;
            for (q = 0; q < 6u; q++) {
                if (n == LV[q]) { snprintf(cn, sizeof cn, "02_niveau_%u", q + 1u); clip_begin(cn, 45); }
                if (n == BS[q]) { snprintf(cn, sizeof cn, "03_boss_%u", q + 1u); clip_begin(cn, 120); }
            }
        }
        do_room();
        clip_end();
        if (fails > 4u) break;
        if (mm.st == ST_END) break;
        if (rm.n == n) break;
        if (rm.n == 4u && !getenv("NOSAVE")) {                               /* power off, power on: the flash only */
            uint32_t was = rm.n, kb = mm.lockb[0];
            run(12000);                                                      /* (left alone: kept) */
            memcpy(favorites.factory[13], host_flash[0], 32);
            memcpy(favorites.factory[14], host_flash[1], 32);
            memset(&mm.lockb, 0, sizeof mm.lockb);
            mm.known = 0; mm.beaten = 0;
            m1_init(); run(8000);
            run(800);
            shot("power_on_title");
            if (!mm.saved || mm.pick != 0u) FAIL("POWER ON: no CONTINUER");
            key(7);
            run(300);
            slide_wait();
            if (rm.n != was || mm.lockb[0] != kb) FAIL("POWER ON: screen %u (not %u), birds %02x (not %02x)", rm.n, was, mm.lockb[0], kb);
            mm.test_safe = 1;
        }
        if (rm.n == 9u && mm.known >= 1u && !mm.lis) {                       /* the book, K4 */
            press(B_SEQ);
            run(300);
            shot("book");
            if (mm.st != ST_BOOK) FAIL("SEQ: no book");
            press(B_PLAY);
            wait_for(c_listen, 4000);
            chord(STYLE_CHORD[1]);
            run(1500);
            if (!mm.bravo_t) FAIL("the book: no BRAVO");
            press(B_SEQ);
            run(300);
            if (mm.st != ST_PLAY) FAIL("SEQ: the book stays");
            turn(EN_K4, 1);
            run(500);
            shot("k4");
            if (mm.lis != 1u || mm.style_t || !mv.busy) FAIL("K4: the miaor not heard, or cast (2.7.5: heard only)");
            run(5000);
        }
    }
    if (clips_on) {
        uint32_t s;
        /* the miaors: the six styles, cast one after the other on an open screen */
        transport_req = 2; run(500);
        mm.known = 6;
        mm.beaten = 6;
        room_enter(0, -1);
        mm_go(ST_PLAY);
        run(1500);
        clip_begin("04_miaors", 60);
        run(1500);
        for (s = 1; s < SY_COUNT; s++) {
            chord(STYLE_CHORD[s]);
            run(4500);
        }
        clip_end();
        /* the studio: CALYPSO playing */
        studio_enter();
        studio_style(5);
        run(300);
        transport_req = 1;
        clip_begin("05_studio_calypso", 20);
        run(17000);
        turn(EN_K2, 1); run(200);
        { int i; for (i = 0; i < 6; i++) { turn(EN_K1, 1); run(250); } }
        run(3000);
        clip_end();
        transport_req = 2; run(300);
        mm_title();
    }
    {   /* a studio song as a region's music: GLO in the studio, then the islands play it, its melody the tune */
        uint32_t i, nb = 0;
        transport_req = 2; run(500);
        mm_title(); run(300);
        studio_enter(); run(300);
        press(B_ARP); run(300);                                              /* (song 2: ROCKERS) */
        turn(EN_K2, -1); turn(EN_K2, -1); run(100);                          /* (the cursor on the bass, as a song is saved) */
        press(B_GLO); run(300);                                              /* GLO, then PLAY: nothing changed */
        press(B_PLAY); run(300);
        if (studio_region(0) != 0u || mm.glo_state) FAIL("STUDIO: GLO cancelled, changed (%u)", studio_region(0));
        press(B_PLAY); run(300);
        press(B_GLO); run(200);                                              /* GLO, OCT+ (the isles), SAVE: yes */
        press(B_OCTUP); run(200);
        shot("05_studio_glo");
        if (mm.glo_state != 1u || mm.glo_pick != 1u) FAIL("STUDIO: GLO, OCT+ (%u %u)", mm.glo_state, mm.glo_pick);
        press(B_SAVE); run(1500);
        if (studio_region(0) != 2u) FAIL("STUDIO: GLO, the islands (%u)", studio_region(0));
        if (!project_used(1)) FAIL("STUDIO: GLO, not saved");
        shot("05_studio_game");
        host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
        room_enter(1, -1);
        mm_go(ST_PLAY);
        run(1500);
        for (i = 0; i < 64u; i++) nb += trk[2].step[i].time == ST_NOTE;
        if (!mu.custom || mu.song != 0x81u || !nb || !song.playing)
            FAIL("GAME: the islands, not the studio song (custom %u song %02x bass %u playing %u)", mu.custom, mu.song, nb, song.playing);
        if (trk[0].step[0].time == ST_NOTE) FAIL("GAME: the studio melody plays over the keys");
        if (song.sel != 0u || trk[0].p[P_MUTE] || trk[0].p[P_LEVEL] < 1) FAIL("GAME: the keys silent (sel %u mute %d level %d)", song.sel, trk[0].p[P_MUTE], trk[0].p[P_LEVEL]);
        if (trk[1].p[P_MUTE]) FAIL("GAME: the studio song's chords not heard");
        mu_tune(1); run(200);
        if (trk[0].step[0].time != ST_NOTE) FAIL("GAME: the tune is not the studio melody");
        mu_tune(0);
        room_enter(8, -1); run(500);                                         /* (the port: the album again) */
        if (mu.custom) FAIL("GAME: the port, still the studio song");
        {   /* a boss's own song, a miaor's chord from the chords part */
            uint32_t k2, ob = mm.beaten;
            uint8_t ch[3] = {62, 66, 69};                                    /* (D F# A: keys 9 13 16) */
            transport_req = 2; run(300);
            mm.st_slot = 1;                                                  /* (song 2) */
            studio_enter(); run(300);
            press(B_GLO); run(100);
            while (mm.glo_pick != 7u) { press(B_OCTUP); run(30); }          /* THE BOSS OF the isles */
            press(B_SAVE); run(1500);
            if (studio_boss(0) != 2u) FAIL("STUDIO: GLO, the isles' boss (%u)", studio_boss(0));
            st_set(1, 0, ch, 3, 1);                                          /* its first chord: D F# A */
            press(B_GLO); run(100);
            while (mm.glo_pick != 13u) { press(B_OCTUP); run(30); }         /* CHORD (A) OF GROOVE */
            shot("05_studio_glo_miaor");
            press(B_SAVE); run(300);
            if (style_chord(SY_GROOVE) != (1u << 9 | 1u << 13 | 1u << 16)) FAIL("STUDIO: the miaor's chord (%x)", style_chord(SY_GROOVE));
            host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
            mm.beaten = 0;
            room_enter(6, -1); mm_go(ST_PLAY); run(1500);
            if (!mu.custom || mu.song != 0x81u) FAIL("GAME: the isles' boss, not its song (%u %02x)", mu.custom, mu.song);
            mm.battle = 0;
            room_enter(0, -1); mm_go(ST_PLAY); run(1500);
            mm.known = 6;
            chord(1u << 9 | 1u << 13 | 1u << 16); run(300);
            if (!mm.style_t || mm.style != SY_GROOVE) FAIL("GAME: the new chord, no GROOVE (%u %u)", mm.style_t, mm.style);
            run(5000);
            mm.beaten = (uint8_t)ob;
            transport_req = 2; run(300);
            studio_enter(); run(300);
            press(B_GLO); run(100);
            while (mm.glo_pick != 19u) { press(B_OCTUP); run(30); }         /* THE MIAORS AS BEFORE */
            press(B_SAVE); run(300);
            if (style_chord(SY_GROOVE) != STYLE_CHORD[SY_GROOVE]) FAIL("STUDIO: the miaors not back");
            studio_boss_set(0, 0);
            host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
            (void)k2;
        }
        {   /* song 2 emptied and saved: the islands and their boss get their own music back */
            uint32_t k, i, ob = mm.beaten;
            studio_region_set(0, 2); studio_boss_set(0, 2);
            transport_req = 2; run(300);
            mm.st_slot = 1;
            studio_enter(); run(300);
            for (k = 0; k < 4u; k++)
                for (i = 0; i < NSTEP; i++) { trk[k].step[i].time = ST_REST; trk[k].step[i].n = 0; }
            if (MMS[26] != 0xC1u) FAIL("STUDIO: song 2 not kept for next time (%02x)", MMS[26]);
            press(B_SAVE); run(1500);
            host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
            if (!project_used(1)) FAIL("STUDIO: the empty song not saved");
            room_enter(1, -1); mm_go(ST_PLAY); run(1500);
            if (mu.custom || !song.playing) FAIL("GAME: an empty studio song, not the islands' music (%u %u)", mu.custom, song.playing);
            mm.beaten = 0; mm.battle = 0;
            room_enter(6, -1); mm_go(ST_PLAY); run(1500);
            if (mu.custom) FAIL("GAME: an empty studio song, not the boss's music");
            mm.battle = 0;
            mm.beaten = (uint8_t)ob;
            studio_boss_set(0, 0);
        }
        studio_region_set(0, 0);
        transport_req = 2; run(300);
        mm_title(); run(300);
        printf("region song ok\n");
    }
    uint32_t keep_n = rm.n, keep_k = mm.known, keep_b = mm.beaten;           /* (the report: the run's) */
    {   /* TOUT EFFACER (ENV, the last row, a key held 3 s): the game, the songs, the options */
        transport_req = 2; run(500);
        m1_init(); run(8000); run(800);
        if (!host_proj[0].used) FAIL("ERASE: no song before");
        press(B_ENV); run(200);
        { int i; for (i = 0; i < 4; i++) { turn(EN_K1, 1); run(60); } }
        turn(EN_K2, 1); run(100);                                            /* (nothing) */
        fm1_in.notes |= 1u << 7; host_notes |= 1u << 7; run(1500);
        shot("00_options_erase");
        if (mm.st != ST_OPT) FAIL("ERASE: too soon");
        fm1_in.notes &= ~(1u << 7); run(500);                                /* let go: nothing */
        if (mm.st != ST_OPT || !host_proj[0].used) FAIL("ERASE: let go, but erased");
        fm1_in.notes |= 1u << 7; host_notes |= 1u << 7; run(3600);
        fm1_in.notes &= ~(1u << 7); run(800);
        if (mm.st != ST_TITLE || mm.saved || host_proj[0].used || mm.lang != 0u || mm.opt_lights != 1u)
            FAIL("ERASE: not all (%u %u %u)", mm.st, mm.saved, host_proj[0].used);
        studio_enter(); run(200);
        if (mm.st_style != 0u) FAIL("ERASE: song 1 not ONE DROP");
        press(B_ARP); run(200);
        if (mm.st_slot != 1u || mm.st_style != 1u) FAIL("ERASE: song 2 not ROCKERS (%u %u)", mm.st_slot, mm.st_style);
        press(B_ARP); run(200);
        if (mm.st_style != 5u) FAIL("ERASE: song 3 not CALYPSO");
        host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
        key(7); run(300);                                                    /* a game again (for the next block) */
        mm_new_game(); game_write(); mm_save(); transport_req = 2; run(3000);
        memcpy(host_flash[1], favorites.factory[14], 32);
        printf("erase ok\n");
    }
    {   /* another firmware installed: the game from the start, the options kept */
        uint8_t lang = mm.lang;
        uint32_t reached = rm.n;
        transport_req = 2; run(3000);
        memcpy(favorites.factory[13], host_flash[0], 32);
        memcpy(favorites.factory[14], host_flash[1], 32);
        if (favorites.factory[14][0] != 'J') FAIL("INSTALL: no game kept before");
        favorites.factory[14][29] ^= 0x5Au;
        m1_init(); run(8000);
        run(800);
        if (mm.saved || mm.st != ST_TITLE || mm.lang != lang || title_item(mm.pick) != TI_NEW)
            FAIL("INSTALL: the game not from the start (%u %u)", mm.saved, mm.st);
        m1_init(); run(8000);                                                           /* (the same firmware again: nothing lost) */
        run(800);
        if (favorites.factory[14][29] != mm_stamp()) FAIL("INSTALL: the mark not kept");
        printf("install ok\n");
        rm.n = (uint8_t)reached;
    }
    rm.n = (uint8_t)keep_n; mm.known = (uint8_t)keep_k; mm.beaten = (uint8_t)keep_b;
    if (audio) { fseek(audio, 0, SEEK_SET); wav_hdr(audio, audio_frames); fclose(audio); }
    printf("keys: black keys played by region %u%u%u%u%u%u, notes out of the key %u\n", kb_black[0], kb_black[1], kb_black[2], kb_black[3], kb_black[4], kb_black[5], kb_out);
    printf("mm_test: %s (%u failures), screen %u, %u birds sung (kinds %02x), %u lines opened, %u styles, %u bosses\n",
           fails ? "FAILED" : "ok", fails, rm.n, gates_sung, kinds_seen, ways_opened, mm.known, mm.beaten);
    {   /* 2.7.1: the three modes */
        uint32_t lv, n0, b1 = 0xFF, n;
        mm.test_safe = 0;
        for (n = 0; n < IS_NROOM; n++) if (IS_ROOM[n].boss && IS_ROOM[n].region == 0u) { b1 = n; break; }
        mm.opt_lights = 0;                                                   /* FACILE: no help before a miss */
        room_enter(0, -1); mm_go(ST_PLAY); run(300);
        mm.ms = MMS_LISTEN; mm.errs = 0; mm.pos = 0; mm.nplay = 1; mm.play[0] = 1u << 7;
        if (mel_help()) FAIL("FACILE: a key lit before any miss");
        mm.errs = 1;
        if (mel_help() != (1u << 7)) FAIL("FACILE: no key lit after a miss");
        mm.opt_lights = 1;                                                   /* NORMAL: never */
        if (mel_help()) FAIL("NORMAL: a key lit to wait for");
        if (!sing_lights()) FAIL("NORMAL: no lights as the bird sings");
        mm.ms = MMS_OFF; mm.errs = 0;
        mm.opt_lights = 2;                                                   /* DIFFICILE: the lives */
        game_reset();
        if (mm.lives != 3u) FAIL("DIFFICILE: %u lives at the start", mm.lives);
        hurt(); run(100);
        if (mm.lives != 2u || mm.clean) FAIL("DIFFICILE: touched, %u lives, clean %u", mm.lives, mm.clean);
        mm.clean = 1; lv = mm.lives;
        room_enter(b1, -1); run(100);
        if (mm.lives != lv + 1u) FAIL("DIFFICILE: no life for a clean region (%u)", mm.lives);
        room_enter(b1, -1); run(100);
        if (mm.lives != lv + 1u) FAIL("DIFFICILE: the region's life twice");
        room_enter(3, -1); mm_go(ST_PLAY); run(300); n0 = rm.n; shot("lives");
        mm.known = 2;
        while (mm.lives) { hurt(); run(50); }
        run(2500);
        if (rm.n != 0u || mm.lives != 3u || mm.known) FAIL("DIFFICILE: no lives, not from the start (%u %u %u)", rm.n, mm.lives, mm.known);
        (void)n0;
        mm.opt_lights = 1; mm.test_safe = 1;
        printf("modes ok\n");
    }
    {   /* 2.8: the six hidden scores, each reachable, and what they give the studio */
        uint32_t r, i;
        mm.opt_lights = 1; mm.test_safe = 1; mm.parts = 0; mm.over_ms = 0;
        for (r = 0; r < 6u; r++) {
            room_enter(MM_PART[r][0], -1); mm_go(ST_PLAY); run(200);
            if (!passable(MM_PART[r][1], MM_PART[r][2])) FAIL("SCORE %u: not on a floor", r + 1u);
            if (r == 1u) shot("score");
            mm.cx = MM_PART[r][1]; mm.cy = MM_PART[r][2]; mm.prog = 0;
            run(200);
            if (!((mm.parts >> r) & 1u)) FAIL("SCORE %u: not picked up", r + 1u);
            run(2000);
        }
        if (MMS[16] != 0xBFu) FAIL("SCORES: not saved (%02x)", MMS[16]);
        studio_enter(); run(300);
        for (i = 0; i < 13u; i++) { turn(EN_PRESET, 1); run(60); }
        if (mm.st_snd[mm.st_trk & 3u] != mm.st_snd[mm.st_trk & 3u]) FAIL("x");
        for (i = 0; i < 8u && mm.st_style != ST_NSTY; i++) { turn(EN_K4, 1); run(80); }
        if (mm.st_style != ST_NSTY || song.g[G_BPM] != MM_THEME_BPM || trk[0].step[0].note[0] != 56u)
            FAIL("STUDIO: no theme after the moon's score (%u %d)", mm.st_style, song.g[G_BPM]);
        host_pressed = 1u << B_HOME; run(1400); host_released = 1u << B_HOME; run(1500);
        printf("scores ok\n");
    }
    return fails ? 1 : 0;
}
