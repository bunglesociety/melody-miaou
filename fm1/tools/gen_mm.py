#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the pictures (palette, sprites) and the five levels made by hand.

The pictures are those validated with Theo (Famille Modular/08 Melody Miaou (FM-1)/dessins): the little black cat of
Modular Compagnon seen from the top, three quarters (front, back, side; 3 steps each), the blue bird who sings the
doors, the goldfish, the star of the way out. One cell of the 80 x 80 grid = 3 x 3 px on the FM-1's 240 x 240 screen.

The levels: a grid of W x H cells (4 x 4 cells a screen), written (2H+1) rows of (2W+1) characters:
  cells (odd row, odd column)   ' ' grass  'S' the start  'E' the way out  '~' water  'O' a ravine  '*' brambles
  edges (one odd, one even)     '#' a hedge  ' ' open  'D' a door that sings (its melody: MELS, in reading order)
  corners (even, even)          anything ('#')
A level ends by teaching a spell (TEACH): 1 the fish (water), 2 the ladder (ravines), 3 the birds (brambles).
Melodies are FM-1 keys: 0 = F3 .. 26 = G5 (7 = C4, the white keys of C: 7 9 11 12 14 16 18 19 21 23).
The doors sing Erik Satie's first Gymnopedie (1888, public domain), a tone down (in C: its opening falls on the white
keys), phrase after phrase from level 1 to 5 (in the order the doors are met; MELS is in reading order). SATIE: the
whole melody, bar by bar, for the levels made from their number (mm_game.c lev_gen takes it on from there).

Out: OUT/mm_sprites.h, OUT/mm_levels.h.   tools/gen_mm.py OUTDIR"""
import math
import sys
from pathlib import Path

import mm_music
import mm_world

# ------------------------------------------------------------------ palette (index 0 = see-through)
PAL = [
    None,
    (23, 20, 29),     # 1 ink (the cat's outline)
    (54, 50, 63),     # 2 the cat's fur
    (43, 39, 51),     # 3 the cat's fur, dark
    (87, 81, 106),    # 4 the cat's fur, light
    (240, 162, 182),  # 5 pink (ears, nose, flowers)
    (243, 207, 90),   # 6 yellow (eyes, flowers, the star)
    (255, 255, 255),  # 7 white (notes lit, flowers)
    (132, 178, 86),   # 8 grass
    (118, 166, 78),   # 9 grass, dark
    (146, 189, 95),   # 10 grass, light
    (66, 124, 58),    # 11 hedge, top
    (98, 158, 72),    # 12 hedge, top light
    (42, 90, 48),     # 13 hedge, face
    (58, 112, 56),    # 14 hedge, face light
    (24, 50, 32),     # 15 hedge, the bottom line
    (126, 82, 44),    # 16 wood
    (96, 62, 34),     # 17 wood, dark
    (160, 108, 60),   # 18 wood, light
    (52, 40, 34),     # 19 brown ink
    (176, 140, 92),   # 20 earth
    (156, 122, 80),   # 21 earth, dark
    (84, 140, 206),   # 22 the bird's blue
    (243, 180, 60),   # 23 beak, orange
    (70, 140, 210),   # 24 water
    (150, 205, 240),  # 25 water, light
    (44, 96, 168),    # 26 water, dark
    (36, 28, 26),     # 27 the ravine's depth
    (92, 72, 54),     # 28 the ravine's walls
    (64, 46, 58),     # 29 thorns
    (52, 92, 46),     # 30 brambles, green
    (156, 46, 90),    # 31 berries
    (240, 118, 48),   # 32 the fish, orange
    (255, 186, 96),   # 33 the fish, light
    (150, 170, 140),  # 34 a note, off
    (238, 224, 194),  # 35 paper
    (214, 196, 160),  # 36 paper, dark
    (60, 44, 36),     # 37 paper ink
    (232, 150, 56),   # 38 the star, orange
    (150, 108, 204),  # 39 the purple bird (doors to find by ear)
    (200, 120, 60),   # 40 a flower's heart
    (112, 156, 70),   # 41 shadow on the grass
    (190, 80, 60),    # 42 red (the title's heart)
]
NPAL = len(PAL)

# ------------------------------------------------------------------ sprites: characters -> palette index
KEY = {'.': 0, 'o': 1, 'K': 2, 'D': 3, 'L': 4, 'P': 5, 'Y': 6, 'w': 7, 'n': 5, 'B': 22, 'b': 23, 'f': 32, 'F': 33,
       'r': 19, 's': 6, 'S': 38, 'g': 34, 'W': 7, 'V': 39, 'h': 42}

CAT = {}
CAT['down0'] = """
.o.......o..
oPo.....oPo.
oPKoooooKPo.
oKKKKKKKKKo.
oKwYKKKwYKo.
oKoYKKKoYKo.
oKKKKnKKKKo.
.oKKKKKKKo..
..oKKKKKo.oo
.oKLKKKLKooK
.oKKKKKKKoKo
.oKoKKKoKoo.
..o.ooo.o...
"""
CAT['down1'] = """
.o.......o..
oPo.....oPo.
oPKoooooKPo.
oKKKKKKKKKo.
oKwYKKKwYKo.
oKoYKKKoYKo.
oKKKKnKKKKo.
.oKKKKKKKo..
..oKKKKKo.oo
.oKLKKKLKooK
.oKKKKKKKoKo
.oKoKKKKo.o.
..o..oo.....
"""
CAT['down2'] = """
.o.......o..
oPo.....oPo.
oPKoooooKPo.
oKKKKKKKKKo.
oKwYKKKwYKo.
oKoYKKKoYKo.
oKKKKnKKKKo.
.oKKKKKKKo..
..oKKKKKo.oo
.oKLKKKLKooK
.oKKKKKKKoKo
..oKKKKoKoo.
....oo..o...
"""
CAT['happy'] = """
.o.......o..
oPo.....oPo.
oPKoooooKPo.
oKKKKKKKKKo.
oKKYKKKKYKo.
oKYKYKKYKYo.
oKKKKnKKKKo.
.oKKKKKKKo..
..oKKKKKo.oo
.oKLKKKLKooK
.oKKKKKKKoKo
.oKoKKKoKoo.
..o.ooo.o...
"""
CAT['up0'] = """
.o.......o..
oKo.....oKo.
oKKoooooKKo.
oKKKKKKKKKo.
oKKKLLLKKKo.
oKKKKKKKKKo.
oKKKKKKKKKo.
.oKKKKKKKo..
..oKKKKKo...
.oKKKoKKKo..
.oKKKoKKKo..
.oKoKoKoKo..
..o.oKo.o...
.....o......
"""
CAT['up1'] = CAT['up0'].replace(".oKoKoKoKo..\n..o.oKo.o...", ".oKoKoKKo...\n..o.oKoo....")
CAT['up2'] = CAT['up0'].replace(".oKoKoKoKo..\n..o.oKo.o...", "..oKKoKoKo..\n....oKo.o...")

_TOP = """
.........o....o..
........oKo..oPo.
........oKKooKPo.
.o......oKKKKKKKo
oKo.....oKKKKKwYo
oKo.....oKKKKKoYo
.oKooooooKKKKKKKn
..oKKKKKKKKKKKKo.
..oKLLLKKKKKKKo..
..oKKKKKKKKKKo...
..oKKKKKKKKKKo...
"""


def _legs(cols):
    r1 = ['.'] * 17
    r2 = ['.'] * 17
    for c in cols:
        r1[c - 1] = 'o' if r1[c - 1] == '.' else r1[c - 1]
        r1[c] = 'K'
        r1[c + 1] = 'o' if r1[c + 1] == '.' else r1[c + 1]
        r2[c] = 'o'
    return ''.join(r1) + '\n' + ''.join(r2)


CAT['right0'] = _TOP.strip('\n') + '\n' + _legs([3, 5, 10, 12])
CAT['right1'] = (_TOP.strip('\n') + '\n' + _legs([2, 6, 9, 13])) \
    .replace(".o......", "........", 1).replace("oKo.....oKKKKKwYo", ".oKo....oKKKKKwYo") \
    .replace("oKo.....oKKKKKoYo", "..oKo...oKKKKKoYo").replace(".oKooooooKKKKKKKn", "..oKoooooKKKKKKKn")
CAT['right2'] = _TOP.strip('\n') + '\n' + _legs([4, 6, 11, 13])

BIRD = {}
BIRD['bird'] = """
...oo..
..oBBo.
ooBwoBo
oBBBBbb
oBBBBo.
.oooo..
..o.o..
"""
BIRD['bird_sing'] = """
...oo..
..oBBob
ooBwoB.
oBBBBob
oBBBBo.
.oooo..
..o.o..
"""
BIRD['fly0'] = """
o.....o
oB...Bo
.oBoBo.
..oBo..
.oBwBo.
..obo..
"""
BIRD['fly1'] = """
.......
.......
ooBoBoo
oBBBBBo
.oBwBo.
..obo..
"""
FISH = """
....ooo...
.oooFFFo.o
oFfwfffooF
offfffffFo
.ooffffo.o
...ooo....
"""
STAR0 = """
....o....
...oSo...
...oSo...
oooSsSooo
oSssssssSo
.oSsssSo.
.oSsoSso.
oSso.osSo
ooo...ooo
"""
STAR1 = """
.........
....o....
...oSo...
..oSsSo..
.oSsssSo.
..oSsSo..
..oSoSo..
..oo.oo..
.........
"""
NOTE = """
.ww
.w.
.w.
ww.
ww.
"""
HEART = """
.hh.hh.
hhhhhhh
hhhhhhh
.hhhhh.
..hhh..
...h...
"""
LADDER_ICON = """
r.....r
rrrrrrr
r.....r
r.....r
rrrrrrr
r.....r
r.....r
rrrrrrr
r.....r
"""
LANTERN_ICON = """
..o..
.ooo.
oYYYo
oYwYo
oYYYo
.ooo.
..o..
"""
CHORD_ICON = """
.....ww
..ww.w.
..w..w.
..w.ww.
ww.www.
www.ww.
www....
"""


P1 = [[23, 26], [24, 23, 18], [16, 18, 19], [14], [11]]
P2 = [[23, 26], [24, 23, 18], [16, 18, 19], [14], [18], [23], [9]]
P3 = [[14, 16, 17], [21, 19, 16], [19, 17, 16], [19]]
P4 = [[19], [21, 22, 24], [26, 17, 19], [21, 19, 16], [19]]
P5 = [[19], [24], [23], [16, 14, 16], [18, 19, 21], [18, 19, 21], [11]]
P6 = [[19], [24], [22], [16, 17, 22], [21, 19, 17], [21, 19, 17], [10]]
SATIE = P1 + P2 + P3 + P4 + P5 + P1 + P2 + P3 + P4 + P6


MINI = {                 # Melody Miaou 0.3: the round little cat (chosen with Theo: proposition D)
    'side0': [".....o..o..", "....oPooPo.", "o..oKKKKKKo", "Ko.oKKKwYKo", ".KooKKKKKno", ".oKKKKKKKKo",
              ".oKKKKKKKo.", "..oKoooKoo.", "...o...o..."],
    'side1': [".....o..o..", "....oPooPo.", ".o.oKKKKKKo", "oKooKKKwYKo", ".oKoKKKKKno", ".oKKKKKKKKo",
              ".oKKKKKKKo.", "...oKoKoo..", "....o.o...."],
    'back0': ["..o...o..", ".oKo.oKo.", ".oKKKKKo.", "oKKKKKKKo", "oKKKKKKKo", "oKKKKKKKo", "oKKKLKKKo",
              ".oKKKKKo.", ".oKo.oKo.", "..o...o.."],
    'back1': ["..o...o..", ".oKo.oKo.", ".oKKKKKo.", "oKKKKKKKo", "oKKKKKKKo", "oKKKKKKKo", "oKKKLKKKo",
              ".oKKKKKo.", "..oKoKo..", "...o.o..."],
    'front': ["..o...o...", ".oPo.oPo..", ".oKKKKKo..", "oKwYKwYKo.", "oKKKnKKKo.", "oKKKKKKKo.", "oKKKKKKKoo",
              ".oKoooKoKo", "..o...o.o."],
    'happy': ["..o...o...", ".oPo.oPo..", ".oYKKKYo..", "oYKYKYKYo.", "oKKKnKKKo.", "oKKKKKKKo.", "oKKKKKKKoo",
              ".oKoooKoKo", "..o...o.o."],
}


def grid(s):
    rows = s.strip('\n').split('\n')
    w = max(len(r) for r in rows)
    return [r.ljust(w, '.') for r in rows]


SPRITES = [
    ("CAT_D0", grid(CAT['down0'])), ("CAT_D1", grid(CAT['down1'])), ("CAT_D2", grid(CAT['down2'])),
    ("CAT_U0", grid(CAT['up0'])), ("CAT_U1", grid(CAT['up1'])), ("CAT_U2", grid(CAT['up2'])),
    ("CAT_R0", grid(CAT['right0'])), ("CAT_R1", grid(CAT['right1'])), ("CAT_R2", grid(CAT['right2'])),
    ("CAT_HAPPY", grid(CAT['happy'])),
    ("BIRD", grid(BIRD['bird'])), ("BIRD_SING", grid(BIRD['bird_sing'])),
    ("FLY0", grid(BIRD['fly0'])), ("FLY1", grid(BIRD['fly1'])),
    ("FISH", grid(FISH)), ("STAR0", grid(STAR0)), ("STAR1", grid(STAR1)), ("NOTE", grid(NOTE)),
    ("HEART", grid(HEART)), ("LADDER", grid(LADDER_ICON)), ("LANTERN", grid(LANTERN_ICON)),
    ("CHORD", grid(CHORD_ICON)),
] + [("MINI_" + k.upper(), grid("\n".join(v))) for k, v in MINI.items()]

# ------------------------------------------------------------------ the five levels
LEVELS = [
    dict(name="LE JARDIN", teach=1, mels=[[23, 26, 24], [23, 18, 16]], map="""
#################
#S      #       #
# ##### # # ### #
#       #       #
### ##### # # ###
#     D   # #   #
####### # # #####
#       #   D  E#
#################
"""),
    dict(name="LA RIVIERE", teach=2, mels=[[18, 19, 14, 11], [23, 26, 24, 23]], map="""
#################
#S    # #  ~#   #
##### # # ### # #
#     #    ~    #
# # ### ##### ###
#   D     #~#   #
# # ### ### #D###
#     #   #    E#
#################
"""),
    dict(name="LE RAVIN", teach=3, mels=[[18, 16, 18, 19], [14, 18, 23, 9]], map="""
#########################
#S      #     #         #
### # # ### ### # # #####
#           # # # # # # #
# # # ##### # # # # # # #
# # #     # D     #O# D #
# # # # ### # ##### # # #
#           # #       #E#
#########################
"""),
    dict(name="LES RONCES", teach=0, mels=[[16, 19, 17, 16, 19], [14, 16, 17, 21, 19]], map="""
#########################
#S#     #       # #     #
# # # # # # # #D# # #####
#     # # #   #       # #
####### # # ##### # ### #
#   D   #       # #  *  #
# ########### # ### ### #
#          *      #   #E#
#########################
"""),
    dict(name="LA FORET", teach=0, mels=[[19, 21, 22, 24, 26], [19, 24, 23, 16, 14, 16], [17, 19, 21, 19, 16, 19]], map="""
#################
#S    #     #   #
##### # # # # # #
#     # # #~#   #
# ##### ### # # #
# # # # #     # #
# # # # ##### # #
#     D   # #   #
########### # # #
#   D   # D # # #
# # # # # # ### #
#   #   # #    O#
# ### ### #######
# #    *#       #
# ##### ### ### #
#  E#           #
#################
"""),
]


def check_level(i, lv):
    rows = [r for r in lv['map'].strip('\n').split('\n')]
    h2, w2 = len(rows), len(rows[0])
    for r in rows:
        if len(r) != w2:
            raise SystemExit(f"level {i + 1}: row of {len(r)} chars, not {w2}: {r!r}")
    if (w2 - 1) % 2 or (h2 - 1) % 2:
        raise SystemExit(f"level {i + 1}: size")
    w, h = (w2 - 1) // 2, (h2 - 1) // 2
    if w % 4 or h % 4 or w > 16 or h > 12:
        raise SystemExit(f"level {i + 1}: {w} x {h} cells (multiples of 4, at most 16 x 12)")
    doors = sum(r.count('D') for r in rows)
    if doors != len(lv['mels']):
        raise SystemExit(f"level {i + 1}: {doors} doors, {len(lv['mels'])} melodies")
    for r in (0, h2 - 1):
        if set(rows[r]) - {'#'}:
            raise SystemExit(f"level {i + 1}: the border")
    # every way from S to E goes through every door and every obstacle (they are the level)
    S = E = None
    for y in range(h):
        for x in range(w):
            c = rows[2 * y + 1][2 * x + 1]
            if c == 'S':
                S = (x, y)
            if c == 'E':
                E = (x, y)

    def reach(open_doors, passable):
        seen = {S}
        st = [S]
        while st:
            x, y = st.pop()
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if not (0 <= nx < w and 0 <= ny < h):
                    continue
                e = rows[2 * y + 1 + dy][2 * x + 1 + dx]
                if e == '#' or (e == 'D' and not open_doors):
                    continue
                c = rows[2 * ny + 1][2 * nx + 1]
                if c in '~O*' and c not in passable:
                    continue
                if (nx, ny) not in seen:
                    seen.add((nx, ny))
                    st.append((nx, ny))
        return seen
    if E not in reach(True, '~O*'):
        raise SystemExit(f"level {i + 1}: no way out")
    if E in reach(False, '~O*'):
        raise SystemExit(f"level {i + 1}: a way around the doors")
    for c in '~O*':
        if any(c in r for r in rows) and E in reach(True, '~O*'.replace(c, '')):
            raise SystemExit(f"level {i + 1}: a way around {c}")
    return w, h


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    o = ["/* generated by tools/gen_mm.py: Melody Miaou's pictures */",
         f"#define MM_NPAL {NPAL}",
         "static const uint16_t MM_PAL[MM_NPAL] = {"]
    for c in PAL:
        r, g, b = c or (0, 0, 0)
        o.append("    0x%04X," % (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)))
    o.append("};")
    o.append("typedef struct { uint8_t w, h; const uint8_t *px; } mm_spr_t;")
    names = []
    for name, rows in SPRITES:
        data = []
        for r in rows:
            for ch in r:
                if ch not in KEY:
                    raise SystemExit(f"sprite {name}: {ch!r}")
                data.append(KEY[ch])
        o.append(f"static const uint8_t MMS_{name}[{len(data)}] = {{{', '.join(map(str, data))}}};")
        names.append((name, len(rows[0]), len(rows)))
    o.append("enum { " + ", ".join(f"MSP_{n}" for n, _, _ in names) + ", MSP_N };")
    o.append("static const mm_spr_t MM_SPR[MSP_N] = {")
    for n, w, h in names:
        o.append(f"    {{{w}, {h}, MMS_{n}}},")
    o.append("};")
    (out / "mm_sprites.h").write_text("\n".join(o) + "\n")

    o = ["/* generated by tools/gen_mm.py: Melody Miaou's five levels made by hand (see the tool) */",
         f"#define MM_NLEV {len(LEVELS)}",
         "typedef struct { uint8_t w, h, teach, ndoor; const char *name, *map; const uint8_t *mel; } mm_hand_t;"]
    for i, lv in enumerate(LEVELS):
        w, h = check_level(i, lv)
        mel = []
        for m in lv['mels']:
            if not 2 <= len(m) <= 8 or any(not 0 <= k <= 26 for k in m):
                raise SystemExit(f"level {i + 1}: melody {m}")
            mel += [len(m)] + m
        o.append(f"static const uint8_t MM_MEL{i}[{len(mel)}] = {{{', '.join(map(str, mel))}}};")
        o.append(f"static const char MM_MAP{i}[] =")
        for r in lv['map'].strip('\n').split('\n'):
            o.append(f'    "{r}"')
        o.append(";")
    flat, starts = [], []
    for u in SATIE:
        starts.append(len(flat))
        flat += u
    starts.append(len(flat))
    o.append(f"#define MM_SATIE_NU {len(SATIE)}   /* the Gymnopedie No 1, a tone down: its bars (notes from MM_SATIE_U[i]) */")
    o.append(f"static const uint8_t MM_SATIE[{len(flat)}] = {{{', '.join(map(str, flat))}}};")
    o.append(f"static const uint8_t MM_SATIE_U[{len(starts)}] = {{{', '.join(map(str, starts))}}};")
    o.append("static const mm_hand_t MM_HAND[MM_NLEV] = {")
    for i, lv in enumerate(LEVELS):
        rows = lv['map'].strip('\n').split('\n')
        w, h = (len(rows[0]) - 1) // 2, (len(rows) - 1) // 2
        o.append(f'    {{{w}, {h}, {lv["teach"]}, {len(lv["mels"])}, "{lv["name"]}", MM_MAP{i}, MM_MEL{i}}},')
    o.append("};")
    (out / "mm_levels.h").write_text("\n".join(o) + "\n")

    # Melody Miaou: the 30 towns (tools/mm_world.py), checked: the star reachable, no gate or way to go round
    W = mm_world.LEVELS
    o = ["/* generated by tools/gen_mm.py: Melody Miaou's towns of blocks out of the sea (tools/mm_world.py) */",
         f"#define MM_NWORLD {len(W)}",
         "typedef struct { uint8_t kind, nsing, nplay; uint32_t sing[16], play[8]; } mm_gm_t;",
         "typedef struct { uint8_t w, d, nh, nc, ng, nl, sx, sz, sh, tx, tz, th, teach, land; const char *name;",
         "                 const uint8_t *hm, *house, *climb, *gate, *link; const mm_gm_t *gm; } mm_wl_t;",
         "/* house: x y z colour face deco(0 windows 1 door); climb: x z face y0 y1 kind(0 ladder 1 ivy);",
         " * gate: ax az bx bz h; link: kind ax az bx bz h; gm: the gate's music (kind GK_*, steps: keys together) */",
         "static const int16_t MM_COS[64] = {" + ", ".join(str(round(4096 * math.cos(i * math.pi / 32))) for i in range(64)) + "};"]
    COL = "mlybw"
    KIND = "RFCQAO"
    musics = []
    for i, L in enumerate(W):
        mm_world.check(L, i)
        hm = [v for row in L['hm'] for v in row]
        if len(L['gates']) > 6 or len(L['links']) > 6:
            raise SystemExit(f"world {i + 1}: too many gates or ways")
        hs = [v for (x, y, z, c, f, dc) in L['houses'] for v in (x, y, z, COL.index(c), f, 1 if dc == 'door' else 0)]
        cl = [v for (x, z, f, y0, y1, k) in L['climbs'] for v in (x, z, f, y0, y1, 1 if k == 'vine' else 0)]
        mus = mm_music.level_music(Path(__file__).resolve().parent.parent / "music" / f"{L['music']}.mid")
        if len(mus['gates']) < len(L['gates']):
            raise SystemExit(f"world {i + 1}: {len(L['gates'])} gates, music/{L['music']}.mid has {len(mus['gates'])}")
        musics.append(mus)
        gt = [v for (a, b, h) in L['gates'] for v in (a[0], a[1], b[0], b[1], h)]
        lk = [v for (k, a, b, h) in L['links'] for v in (k, a[0], a[1], b[0], b[1], h)]
        for nm, v in (("HM", hm), ("HS", hs), ("CL", cl), ("GT", gt), ("LK", lk)):
            o.append(f"static const uint8_t MW_{nm}{i}[{max(1, len(v))}] = {{{', '.join(map(str, v)) or '0'}}};")
        gms = []
        for g in mus['gates'][:len(L['gates'])]:
            mask = lambda st: sum(1 << k for k in st)
            sing = [mask(s) for s in g['sing']] + [0] * (16 - len(g['sing']))
            play = [mask(s) for s in g['play']] + [0] * (8 - len(g['play']))
            gms.append(f"{{{KIND.index(g['kind'])}, {len(g['sing'])}, {len(g['play'])}, "
                       f"{{{', '.join(hex(x) + 'u' for x in sing)}}}, {{{', '.join(hex(x) + 'u' for x in play)}}}}}")
        o.append(f"static const mm_gm_t MW_GM{i}[{max(1, len(gms))}] = {{{', '.join(gms) or '{0}'}}};")
    o.append("static const mm_wl_t MM_WORLD[MM_NWORLD] = {")
    for i, L in enumerate(W):
        (sx, sz, sh), (tx, tz, th) = L['start'], L['star']
        o.append(f'    {{{len(L["hm"][0])}, {len(L["hm"])}, {len(L["houses"])}, {len(L["climbs"])}, {len(L["gates"])}, '
                 f'{len(L["links"])}, {sx}, {sz}, {sh}, {tx}, {tz}, {th}, {L["teach"]}, {L["land"]}, "{L["name"]}", '
                 f'MW_HM{i}, MW_HS{i}, MW_CL{i}, MW_GT{i}, MW_LK{i}, MW_GM{i}}},')
    o.append("};")
    (out / "mm_world.h").write_text("\n".join(o) + "\n")

    # the music of each town (music/NAME.mid, tools/mm_music.py): the tune and three layers (16ths)
    o = ["/* generated by tools/gen_mm.py: Melody Miaou's music, from music/NAME.mid (tools/mm_music.py) */",
         "typedef struct { uint8_t step, len, n, vel; uint8_t note[4]; } mm_ev_t;",
         "typedef struct { uint8_t eng, preset, level, nstep, nev; const mm_ev_t *ev; } mm_part_t;",
         "typedef struct { uint8_t bpm, tdiv, tlen, ntune; const mm_ev_t *tune; mm_part_t part[3]; } mm_song_t;",
         "/* tdiv: the tune's steps, P_SDIV (1 eighths, 0 quarters) */"]
    for i, m in enumerate(musics):
        ev = ", ".join("{" + f"{s}, {ln}, {len(ks)}, 100, {{" + ", ".join(str(k + 53) for k in ks) +
                       ", 0" * (4 - len(ks)) + "}}" for (s, ln, ks) in m['tune'])
        o.append(f"static const mm_ev_t MU_T{i}[{len(m['tune'])}] = {{{ev}}};")
        for j, (eng, pre, lvl, n16, evs) in enumerate(m['parts']):
            ev = ", ".join(f"{{{s16}, {l16}, {len(ns)}, {v}, {{{', '.join(map(str, ns + [0] * (4 - len(ns))))}}}}}"
                           for (s16, l16, ns, v) in evs)
            o.append(f"static const mm_ev_t MU_P{i}_{j}[{len(evs)}] = {{{ev}}};")
    o.append("static const mm_song_t MM_SONG[MM_NWORLD] = {")
    for i, m in enumerate(musics):
        parts = ", ".join(f"{{{e}, {p}, {lv}, {n16}, {len(evs)}, MU_P{i}_{j}}}" for j, (e, p, lv, n16, evs) in enumerate(m['parts']))
        o.append(f"    {{{m['bpm']}, {m['tdiv']}, {m['tlen']}, {len(m['tune'])}, MU_T{i}, {{{parts}}}}},")
    o.append("};")
    (out / "mm_music.h").write_text("\n".join(o) + "\n")
    print(f"melody miaou: {len(SPRITES)} sprites, {len(LEVELS)} levels -> {out}")
    import mm_isle                                                   # 2.0: the island seen from above
    mm_isle.main(out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/gen")
