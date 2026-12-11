#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou 2.0: the island of melodies, seen from above, screen by screen, in the
four greens.

The world: 36 screens in a row of six regions (the islands, the port, the mountain, the gardens, the town at night,
the moon), one screen a level of the album's music (music/NAME.mid: its gates' phrases, its tune, its arrangement),
each region ending with its boss. A screen: 10 x 10 tiles of 8 x 8 (the FM-1's 80 x 80 grid, 3 px a cell).
The way goes from the screen's entry door to its exit door (east, or south: the regions turn at their bosses), across
walls of the region's kind (palms, crates, rocks, hedges, houses, moon rocks), each with one opening:
  a bird on a fence     sings; play it back and it flies off (the screen's gates, in order; 3 at most a screen)
  a miaor's line        water, a ravine, brambles, a boulder, a dark fog: its crossing opens to its miaor
The "wrong notes" (enemies) walk up and down between the walls on the beat; touched, the cat goes back to the door.

Out: OUT/mm_isle.h (the screens, the tiles' pictures, the new sprites).   tools/mm_isle.py OUTDIR
A check: every screen's exit reached only through all its openings, each one needed, in order."""
import random
import sys
from collections import deque
from pathlib import Path

W = H = 10
FLOOR, WALL, BLOCK, WATER, FLOWER, LOCK, OBST, DOOR, BGATE, BOSS = range(10)
REGION_EN = ["THE ISLANDS", "THE PORT", "THE MOUNTAIN", "THE GARDENS", "NIGHT TOWN", "THE MOON"]
REGIONS = [  # name, levels, the way's direction (1 east, 2 south), the boss
    ("LES ILES", list(range(1, 7)), 1, "LE CRABE BEMOL"),
    ("LE PORT", list(range(7, 13)), 2, "LE GOELAND FAUX"),
    ("LA MONTAGNE", list(range(13, 19)), 1, "LE YETI GRINCANT"),
    ("LES JARDINS", list(range(19, 25)), 2, "LA CHENILLE AIGRE"),
    ("LA VILLE DE NUIT", list(range(25, 30)), 1, "LE HIBOU DESACCORDE"),
    ("LA LUNE", [30], 2, "LE ROI FAUSSE-NOTE"),
]
MIAOR = {1: "POISSON", 2: "ECHELLE", 3: "OISEAUX", 4: "ACCORD", 5: "LANTERNE"}
# the enemies a screen (by level): none at first, then one, then two
def n_enemies(level):
    return 0 if level <= 2 else 1 if level <= 10 else 2


def opposite(d):
    return {1: 0, 2: 3, 0: 1, 3: 2}[d]   # 0 W, 1 E, 2 N, 3 S


def bfs(t, start, passable):
    seen = {start}
    q = deque([start])
    while q:
        x, y = q.popleft()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < W and 0 <= ny < H and (nx, ny) not in seen and passable(t[ny][nx], nx, ny):
                seen.add((nx, ny))
                q.append((nx, ny))
    return seen


def walk_ok(v):
    return v in (FLOOR, FLOWER, DOOR)


def gen_room(rng, nlock, obst, nen, door_in, door_out):
    """a screen going west -> east (door_in row on x 0, door_out row on x 9): its tiles, locks [(x, y)], the
    obstacle's crossing (x, y) or None, enemies [(x, y, lo, hi)] (columns, up and down)"""
    for _ in range(2000):
        t = [[WALL] * W for _ in range(H)]
        for y in range(1, H - 1):
            for x in range(1, W - 1):
                t[y][x] = FLOOR
        ey = door_in if door_in is not None else rng.randint(2, 7)
        xy = door_out if door_out is not None else rng.randint(2, 7)
        if door_in is not None:
            t[ey][0] = DOOR
        t[xy][W - 1] = DOOR
        nw = nlock + (1 if obst else 0)
        opts = {0: [[]], 1: [[c] for c in range(4, 6)],                   # (bands 2 tiles wide at least)
                2: [[a, b] for a in range(3, 8) for b in range(a + 3, 8)]}[nw]
        cols = rng.choice(opts)
        obst_at = None
        if obst:
            obst_at = 0 if obst[1] == "first" else min(1, nw - 1) if nw > 1 else 0
        locks, cross = [], None
        for i, c in enumerate(cols):
            r = rng.randint(1, H - 2)
            is_ob = obst and i == obst_at
            for y in range(1, H - 1):
                t[y][c] = OBST if is_ob else WALL
            if is_ob:
                cross = (c, r)
            else:
                t[r][c] = LOCK
                locks.append((c, r))
        # bands between the walls: a few bushes, flowers, a pond
        bands = []
        edges = [0] + cols + [W - 1]
        for a, b in zip(edges, edges[1:]):
            bands.append(list(range(a + 1, b)))
        keep = set()
        for (c, r) in locks + ([cross] if cross else []):
            keep |= {(c - 1, r), (c + 1, r)}
        keep |= {(1, ey), (W - 2, xy)}
        for band in bands:
            if not band:
                continue
            for _ in range(rng.randint(0, 2 + len(band))):
                x, y = rng.choice(band), rng.randint(1, H - 2)
                if (x, y) in keep or t[y][x] != FLOOR:
                    continue
                t[y][x] = BLOCK
            for _ in range(rng.randint(1, 4)):
                x, y = rng.choice(band), rng.randint(1, H - 2)
                if t[y][x] == FLOOR and (x, y) not in keep:
                    t[y][x] = FLOWER
        # the check: through the openings only, each needed, in order
        start = (0, ey) if door_in is not None else (1, ey)
        if t[start[1]][start[0]] not in (FLOOR, DOOR, FLOWER):
            continue
        goal = (W - 1, xy)
        order = sorted(locks + ([cross] if cross else []))
        ok = True
        opened = set()
        for i in range(len(order) + 1):
            reach = bfs(t, start, lambda v, x, y: walk_ok(v) or (x, y) in opened)
            if i < len(order):
                c, r = order[i]
                if goal in reach or not any((c + dx, r) in reach for dx in (-1,)):
                    ok = False
                    break
                opened.add((c, r))
            else:
                if goal not in reach:
                    ok = False
        if not ok:
            continue
        # every floor tile reachable at the end (no closed pockets)
        reach = bfs(t, start, lambda v, x, y: walk_ok(v) or (x, y) in opened)
        if any(walk_ok(t[y][x]) and (x, y) not in reach for y in range(H) for x in range(W)):
            continue
        # the enemies: up and down a band's column, a run of 3 floor tiles or more, not at the doors
        ens = []
        cand = [c for band in bands[1:] for c in band] if len(bands) > 1 else [c for c in range(3, W - 2)]
        rng.shuffle(cand)
        for c in cand:
            if len(ens) >= nen:
                break
            runs, run = [], []
            for y in range(1, H - 1):
                if t[y][c] in (FLOOR, FLOWER):
                    run.append(y)
                else:
                    if len(run) >= 3:
                        runs.append(run)
                    run = []
            if len(run) >= 3:
                runs.append(run)
            if not runs:
                continue
            run = max(runs, key=len)
            if any(abs(c - e[0]) < 2 for e in ens):
                continue
            ens.append((c, rng.choice(run), run[0], run[-1]))
        if len(ens) < nen:
            continue
        return t, sorted(locks), cross, ens
    raise SystemExit("mm_isle: a screen could not be made")


def boss_room(door_in, door_out, d_in, d_out):
    t = [[WALL] * W for _ in range(H)]
    for y in range(1, H - 1):
        for x in range(1, W - 1):
            t[y][x] = FLOOR
    for (x, y) in ((2, 2), (7, 2), (2, 7), (7, 7)):
        t[y][x] = BLOCK
    t[3][4] = t[3][5] = t[4][4] = t[4][5] = BOSS
    put = {0: lambda r: (0, r), 1: lambda r: (W - 1, r), 2: lambda r: (r, 0), 3: lambda r: (r, H - 1)}
    ex, ey = put[d_in](door_in)
    t[ey][ex] = DOOR
    if d_out is not None:
        xx, xy = put[d_out](door_out)
        t[xy][xx] = BGATE
    return t


def transpose(t):
    return [[t[x][y] for x in range(W)] for y in range(H)]


def build():
    rooms = []
    prev_out = None          # (side, row/col) of the last screen's exit
    for r, (rname, levels, d, boss) in enumerate(REGIONS):
        side_out = 1 if d == 1 else 3
        for i, lv in enumerate(levels):
            rng = random.Random(1000 + lv * 7)
            side_in = opposite(prev_out[0]) if prev_out else None
            door_in = prev_out[1] if prev_out else None
            obst = None
            if r >= 1 and i == 0:
                obst = (r, "first")                       # the miaor the last boss taught
            elif r >= 2 and i == 3:
                obst = (rng.randint(1, r - 1), "mid")       # an older one
            gates = len(KINDS[lv - 1])
            nlock = min(2 - (1 if obst else 0), gates)
            gsel = [0, gates - 1][:nlock] if nlock == 2 else [gates - 1 if obst else 0]   # (the first, the last)
            # canonical: west -> east. A screen whose way goes south is the same, transposed
            vertical = side_out == 3
            if side_in is not None and side_in in (2, 3) and not vertical:
                pass
            # the entry: on the side opposite the way (a turn after a boss: the boss room's exit side chose it)
            t, locks, cross, ens = gen_room(rng, nlock, obst, n_enemies(lv), door_in if side_in is not None else None,
                                            None)
            if vertical:
                t = transpose(t)
                locks = [(y, x) for (x, y) in locks]
                cross = (cross[1], cross[0]) if cross else None
                ens = [(c, s, lo, hi, 1) for (c, s, lo, hi) in ens]   # (transposed: they go left and right)
                ens = [(s, c, lo, hi, 1) for (c, s, lo, hi, _) in ens]
                si, so = (2 if side_in is not None else None), 3
            else:
                ens = [(c, s, lo, hi, 0) for (c, s, lo, hi) in ens]
                si, so = (0 if side_in is not None else None), 1
            exit_rc = next(k for k in range(H) if (t[k][W - 1] if not vertical else t[H - 1][k]) == DOOR)
            entry_rc = door_in
            start = None
            if side_in is None:                       # the very first screen: he starts inside
                start = next((1, y) for y in range(1, H - 1) if t[y][1] in (FLOOR, FLOWER))
            locks = [(x, y, g) for (x, y), g in zip(locks, gsel)]
            rooms.append(dict(region=r, level=lv, side_in=si, side_out=so, door_in=entry_rc, door_out=exit_rc,
                              t=t, locks=locks, cross=cross, obst=obst[0] if obst else 0, enemies=ens, start=start,
                              boss=0))
            prev_out = (so, exit_rc)
        # the boss: in from where the way came, out towards the next region (or nowhere: the end)
        si = opposite(prev_out[0])
        nd = REGIONS[r + 1][2] if r + 1 < len(REGIONS) else None
        so = (1 if nd == 1 else 3) if nd else None
        door_out = 4 if so is not None else None
        t = boss_room(prev_out[1], door_out, si, so)
        rooms.append(dict(region=r, level=levels[-1], side_in=si, side_out=so, door_in=prev_out[1], door_out=door_out,
                          t=t, locks=[], cross=None, obst=0, enemies=[], start=None, boss=1))
        if so is not None:
            prev_out = (so, door_out)
    return rooms


def check(rooms):
    for i, R in enumerate(rooms):
        t = R["t"]
        for y in range(H):
            for x in range(W):
                if (x in (0, W - 1) or y in (0, H - 1)) and t[y][x] not in (WALL, DOOR, BGATE, OBST):
                    raise SystemExit(f"screen {i}: the border open at {x},{y}")
        if i + 1 < len(rooms):
            a, b = R, rooms[i + 1]
            if a["side_out"] != opposite(b["side_in"]) or a["door_out"] != b["door_in"]:
                raise SystemExit(f"screens {i}/{i + 1}: their doors do not meet")


# ------------------------------------------------------------------ the pictures: 4 shades, 0 the lightest
# tiles 8 x 8 by region (0..5): floor, floor 2, wall, block, water, flower; the lines of the miaors and their crossings
T = {}
T["sand"] = ["00000000", "00000100", "00000000", "01000000", "00000000", "00000010", "00100000", "00000000"]
T["sand2"] = ["00000000", "00000000", "00010000", "00000000", "00000000", "01000001", "00000000", "00000000"]
T["cobble"] = ["00000001", "00000001", "00000001", "11111111", "00010000", "00010000", "00010000", "11111111"]
T["cobble2"] = ["00000001", "00000001", "00000001", "11111111", "00000100", "00000100", "00000100", "11111111"]
T["rock"] = ["00000000", "00010000", "00000010", "01000000", "00000000", "00001000", "01000000", "00000001"]
T["rock2"] = ["00000000", "00000000", "00100000", "00000100", "00000000", "10000000", "00000010", "00000000"]
T["grass"] = ["00000000", "01000100", "00000000", "00010001", "00000000", "01000100", "00000000", "00010001"]
T["grass2"] = ["00000000", "00000000", "00100000", "00000000", "00000010", "00000000", "01000000", "00000000"]
T["pave"] = ["22222223", "22222223", "22222223", "22222223", "22222223", "22222223", "22222223", "33333333"]
T["pave2"] = ["22222223", "22322223", "22222223", "22222223", "22223223", "22222223", "22222223", "33333333"]
T["dust"] = ["11111111", "11211111", "11111111", "11111121", "12111111", "11111111", "11111211", "11111111"]
T["dust2"] = ["11111111", "11122211", "11211121", "11211121", "11122211", "11111111", "11111111", "11111111"]
T["palm"] = ["02222220", "22322322", "23233232", "02233220", "00033000", "00031000", "00033000", "00133100"]
T["crate"] = ["33333333", "32222223", "32322323", "32233223", "32233223", "32322323", "32222223", "33333333"]
T["boulder"] = ["00333300", "03211230", "32111123", "32111223", "32112223", "32222223", "03222230", "00333300"]
T["hedge"] = ["03333330", "32212223", "32122123", "32221223", "31222213", "32212223", "32222223", "03333330"]
T["house"] = ["33333333", "32222223", "32000023", "32000023", "32333323", "32222223", "32222223", "33333333"]
T["moonrock"] = ["00222200", "02311320", "23111132", "23111332", "23113332", "23333332", "02333320", "00222200"]
T["bush"] = ["00000000", "00333300", "03122130", "31221213", "32212223", "03222230", "00333300", "00000000"]
T["stone"] = ["00000000", "00333000", "03211300", "32111230", "32112230", "03222300", "00333000", "00000000"]
T["water"] = ["22222222", "21122222", "22222222", "22222112", "22222222", "22112222", "22222222", "22222222"]
T["water2"] = ["22222222", "22222222", "22112222", "22222222", "22222222", "22222211", "22222222", "22222222"]
T["flower"] = ["00000000", "00020000", "00202000", "00020000", "00000000", "00000200", "00002020", "00000200"]
T["ravine"] = ["33333333", "32333323", "33333333", "33323333", "33333333", "33333233", "33333333", "32333333"]
T["bramble"] = ["32323232", "23232323", "33213323", "23332333", "32323232", "33233213", "23323323", "32332323"]
T["fog"] = ["33333333", "33323333", "33333333", "32333333", "33333323", "33333333", "33233333", "33333333"]
T["cliff"] = ["22222222", "33333333", "21122112", "22222222", "33333333", "12211221", "22222222", "33333333"]
# the crossings, opened: the fish's back, a ladder, the brambles cut, the slab turned, a lantern's light
T["fishb"] = ["22222222", "22333322", "23200032", "30000003", "30000003", "23200032", "22333322", "22222222"]
T["ladderb"] = ["03000030", "03333330", "03000030", "03000030", "03333330", "03000030", "03000030", "03333330"]
T["cut"] = ["00000000", "01000000", "00000100", "00000000", "00100000", "00000010", "00000000", "01000000"]
T["slab"] = ["11111111", "10000001", "10000001", "10000001", "10000001", "10000001", "10000001", "11111111"]
T["lit"] = ["00000000", "00000000", "00010000", "00111000", "00010000", "00000000", "00000000", "00000000"]
# per region: floor, floor 2, wall, block
STYLE = [("sand", "sand2", "palm", "bush"), ("cobble", "cobble2", "crate", "stone"), ("rock", "rock2", "boulder", "stone"),
         ("grass", "grass2", "hedge", "bush"), ("pave", "pave2", "house", "stone"), ("dust", "dust2", "moonrock", "stone")]
# the miaors' lines and what their crossing becomes
# 2.1: the styles (chords) open them: 1 GROOVE the water (a turtle grooves across), 2 ROCK the cliff (smashed), 3 PUNK
# the brambles, 4 DISCO the dark fog (its ball lights it), 5 TECHNO the ravine (a bridge of light)
OBST_T = {1: ("water", "fishb"), 2: ("cliff", "slab"), 3: ("bramble", "cut"), 4: ("fog", "lit"), 5: ("ravine", "ladderb")}
BOSS_N = [3, 4, 4, 5, 6, 7]       # the boss's phrases, region by region

# sprites in shades ('.' see-through)
S = {}
S["enemy0"] = ["..3333..", ".322223.", "32222223", "32022023", "32322323", "32222223", ".322223.", "3.3..3.3"]
S["enemy1"] = ["........", "..3333..", ".322223.", "32022023", "32322323", "32222223", ".322223.", ".3.33.3."]
S["fence"] = ["........", "3.3.3.3.", "33333333", "3.3.3.3.", "3.3.3.3.", "33333333", "3.3.3.3.", "3.3.3.3."]
S["bgate"] = ["33333333", "31111113", "31333313", "31311313", "31311313", "31333313", "31111113", "33333333"]
S["boss"] = [
    "......3333......",
    "....33222233....",
    "...3222222223...",
    "..322222222223..",
    ".32200222200223.",
    ".32003222003223.",
    "3222002222002223",
    "3222222222222223",
    "3222233333322223",
    "3222322222232223",
    "3222232222322223",
    ".32222333322223.",
    ".32222222222223.",
    "..322222222223..",
    "...33222222333..",
    ".33..333333..33.",
]
# the six bosses, each its own look, two frames (2.2.8)
S["bossk0a"] = ["33............33", "303..........303", "3003........3003", ".333..3..3..333.", "..3...0..0...3..", "..3...3..3...3..", "...3333333333...", "..322223222223..", ".32222232222223.", ".32222233322223.", ".32222232322223.", "..322223332223..", "...3333333333...", "..3.3.3..3.3.3..", ".3..3..3..3..3..", "3...3...33...3.3"]
S["bossk0b"] = ["................", "................", "3..............3", "33....3..3....33", "303...0..0...303", "3003..3..3..3003", ".33333333333333.", "..322223222223..", ".32222232222223.", ".32222233322223.", ".32222232322223.", "..322223332223..", "...3333333333...", "...3.3.33.3.3...", "..3..3.33.3..3..", ".3...3....3...3."]
S["bossk1a"] = ["33............33", "323..........323", "3223........3223", ".3223.3333.3223.", "..3223322332223.", "...3220022223...", "...3223322223...", "....3222222333..", "....32222223113.", "....3222222333..", "....322222233...", ".....322223.....", "......3223......", ".....3.33.3.....", "....3..33..3....", "...33..33..33..."]
S["bossk1b"] = ["................", "......3333......", ".....322223.....", ".....300223.....", ".....3223333....", ".....32223113...", "3....3222333...3", "33..322222223.33", "3233222222223323", ".32222222222223.", "..322222222223..", "...3322222233...", "......3223......", ".....3.33.3.....", "....3..33..3....", "...33..33..33..."]
S["bossk2a"] = ["3.............3.", "33...3.3.3...33.", "323.3333333.323.", "3223322222332223", ".322220222022223", ".322223222322223", "..3222222222223.", "..3220303030223.", "..3223333333223.", "..3222222222223.", ".32222222222223.", "3222222222222223", "3222222222222223", ".322223333222233", ".322223..322223.", ".33333....33333."]
S["bossk2b"] = ["................", "................", ".....3.3.3......", "....3333333.....", "...32222222333..", "..322202220223..", "..322232223223..", "..322222222223..", ".32220303030223.", "3223223333332223", "3223222222222223", "3223222222222223", "3223222222222223", ".33322333322333.", "...322223322223.", "...33333.333333."]
S["bossk3a"] = ["..............3.", ".............3.3", "............3..3", "..........33333.", ".........3222223", "...333..32002023", "..32223.32332323", ".322222332222223", ".3222223.322233.", "3222223..333333.", "32222233322223..", "322222322222233.", ".3333.32222223..", "......32222223..", ".......333333...", "......3.3..3.3.."]
S["bossk3b"] = ["..............3.", ".............3.3", "............3..3", "..........33333.", "..333....3222223", ".32223..32002023", "3222223.32332323", "3222223332222223", "322222332223233.", ".322223.3222233.", "..333...3333333.", "...3333.........", "..322223........", "..322223........", "...3333.........", "..3.3..3.3......"]
S["bossk4a"] = ["3..............3", "33............33", "323..333333..323", ".322322222232223", ".32223333333223.", ".322300030003233", ".323003030300333", ".322300030003233", ".322233303332223", ".32222223222223.", ".32232323232323.", ".32223232323223.", "..322323232323..", "...3322222233...", ".....33..33.....", "....3.3..3.3...."]
S["bossk4b"] = ["3..............3", "33............33", "323..333333..323", ".322322222232223", ".32223333333223.", ".322222232222233", ".323333233332333", ".322222232222233", ".322233303332223", ".32222223222223.", ".32232323232323.", ".32223232323223.", "..322323232323..", "...3322222233...", ".....33..33.....", "....3.3..3.3...."]
S["bossk5a"] = ["...3.3.3.3.....3", "...3030303....30", "...30000003....3", "...333333333...3", "..3222222223...3", "..3220222023...3", "..3222222223..33", "..3223333223.323", "...32222223.3223", "..33333333332233", ".3113222231113..", "3111322223111133", "3111322223111113", "3111322223111113", ".3333222233333..", "....33..33......"]
S["bossk5b"] = ["...3.3.3.3......", "...3030303......", "...30000003.....", "...333333333....", "..3222222223....", "..3220222023....", "..3222222223....", "..3223333223....", "...32222223.....", "..33333333333...", ".311322223111333", "3111322223111223", "3111322223111233", "311132222311113.", ".33332222333333.", "....33..33......"]
S["crown"] = ["3..3..3.", "30303030", "30000003", "33333333"]
S["heart"] = [".33.33.", "3003003", "3000003", ".30003.", "..303..", "...3..."]
S["heart0"] = [".33.33.", "3113113", "3111113", ".31113.", "..313..", "...3..."]
# the styles' clothes (over the cat seen from the front, 10 x 9)
S["hat"] = ["...33333...", "..3111113..", "33111111133"]
S["guitar"] = ["......3", ".....3.", "..333..", ".32223.", "322223.", ".3223..", "..33..."]
S["mohawk"] = ["3.3.3", "33333"]
S["shades"] = ["33333333", ".33..33."]
S["ball"] = [".333.", "30303", "33333", "30303", ".333."]
S["phones"] = ["..3333333..", ".3.......3.", "3.........3", "33.......33", "33.......33"]
S["cap"] = ["..33333..", ".3222223.", "333333333"]
S["chain"] = [".0.0.0."]
S["star"] = ["..3..", ".303.", "30003", ".303.", "3.3.3"]
S["star0"] = ["..3..", ".3.3.", "3...3", ".3.3.", "3.3.3"]
S["dot"] = [".33.", "3223", "3223", ".33."]
S["ring"] = [".333.", "3...3", "3...3", "3...3", ".333."]
S["ringlit"] = [".333.", "32223", "32223", "32223", ".333."]


def rows(name, d):
    r = d[name]
    if any(len(x) != len(r[0]) for x in r):
        raise SystemExit(f"picture {name}: rows of different lengths")
    return r


KINDS = None


mm_album = None


def main(out):
    global KINDS, mm_album
    import mm_album
    KINDS = mm_album.KINDS
    rooms = build()
    check(rooms)
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    o = ["/* generated by tools/mm_isle.py: Melody Miaou 2.0, the island seen from above (see the tool) */",
         f"#define IS_NROOM {len(rooms)}",
         f"#define IS_NREGION {len(REGIONS)}",
         "enum { TI_FLOOR, TI_WALL, TI_BLOCK, TI_WATER, TI_FLOWER, TI_LOCK, TI_OBST, TI_DOOR, TI_BGATE, TI_BOSS };",
         "/* a screen: region, level (1..30: its music, its gates), sides in / out (0 W 1 E 2 N 3 S, 255 none), doors' rows,",
         " * locks (x, y, the level's gate it sings), the miaor's line (its kind, its crossing), enemies (x, y, lo, hi, axis:",
         " * 0 up and down, 1 left and right), the start (the first screen), boss */",
         "typedef struct { uint8_t region, level, side_in, side_out, door_in, door_out, nlock, obst, ox, oy, nen, boss, sx, sy;",
         "                 const uint8_t *t, *lock, *en; } is_room_t;"]
    for i, R in enumerate(rooms):
        flat = [v for row in R["t"] for v in row]
        o.append(f"static const uint8_t IS_T{i}[100] = {{{', '.join(map(str, flat))}}};")
        lk = [v for (x, y, g) in R["locks"] for v in (x, y, g)] or [0]
        o.append(f"static const uint8_t IS_L{i}[{len(lk)}] = {{{', '.join(map(str, lk))}}};")
        en = [v for e in R["enemies"] for v in e] or [0]
        o.append(f"static const uint8_t IS_E{i}[{len(en)}] = {{{', '.join(map(str, en))}}};")
    o.append("static const is_room_t IS_ROOM[IS_NROOM] = {")
    for i, R in enumerate(rooms):
        ox, oy = R["cross"] or (0, 0)
        sx, sy = R["start"] or (0, 0)
        nz = lambda v: 255 if v is None else v
        o.append(f"    {{{R['region']}, {R['level']}, {nz(R['side_in'])}, {nz(R['side_out'])}, {nz(R['door_in'])}, "
                 f"{nz(R['door_out'])}, {len(R['locks'])}, {R['obst']}, {ox}, {oy}, {len(R['enemies'])}, {R['boss']}, "
                 f"{sx}, {sy}, IS_T{i}, IS_L{i}, IS_E{i}}},")
    o.append("};")
    o.append("static const char *const IS_REGION_NAME[IS_NREGION] = {" + ", ".join(f'"{r[0]}"' for r in REGIONS) + "};")
    o.append("static const char *const IS_REGION_EN[IS_NREGION] = {" + ", ".join(f'"{r}"' for r in REGION_EN) + "};")
    o.append("static const char *const IS_BOSS_NAME[IS_NREGION] = {" + ", ".join(f'"{r[3]}"' for r in REGIONS) + "};")
    # the pictures: 2 bits a pixel, a row a uint16 (the leftmost pixel in the top bits)
    names = sorted(T)
    o.append("enum { " + ", ".join(f"MT_{n.upper()}" for n in names) + ", MT_N };")
    o.append("static const uint16_t IS_TILE[MT_N][8] = {")
    for n in names:
        rr = rows(n, T)
        o.append("    {" + ", ".join("0x%04X" % sum(int(c) << (14 - 2 * k) for k, c in enumerate(r)) for r in rr) + "},")
    o.append("};")
    o.append("static const uint8_t IS_STYLE[IS_NREGION][4] = {" +
             ", ".join("{" + ", ".join(f"MT_{n.upper()}" for n in st) + "}" for st in STYLE) + "};")
    o.append("static const uint8_t IS_OBST_T[6][2] = {{0, 0}, " +
             ", ".join(f"{{MT_{a.upper()}, MT_{b.upper()}}}" for k, (a, b) in sorted(OBST_T.items())) + "};")
    sn = sorted(S)
    for n in sn:
        rr = rows(n, S)
        data = [4 if c == '.' else int(c) for r in rr for c in r]
        o.append(f"static const uint8_t ISS_{n.upper()}[{len(data)}] = {{{', '.join(map(str, data))}}};")
    o.append("typedef struct { uint8_t w, h; const uint8_t *px; } is_spr_t;   /* px: shades 0..3, 4 see-through */")
    o.append("enum { " + ", ".join(f"IS_{n.upper()}" for n in sn) + ", IS_SPR_N };")
    o.append("static const is_spr_t IS_SPR[IS_SPR_N] = {" +
             ", ".join(f"{{{len(S[n][0])}, {len(S[n])}, ISS_{n.upper()}}}" for n in sn) + "};")
    # the bosses' phrases: their region's birds' phrases, the last levels first (the moon: the night's too)
    import mm_music
    root = Path(__file__).resolve().parent.parent
    ph = []
    for r, (rname, levels, d, boss) in enumerate(REGIONS):
        pool = []
        for lv in reversed(levels if r < len(REGIONS) - 1 else levels + REGIONS[r - 1][1]):
            m = mm_music.level_music(root / "music" / f"{mm_album.music_name(lv)}.mid")
            pool += [g["play"] for g in m["gates"][:len(KINDS[lv - 1])]]
        pool = [p for p in pool if 2 <= len(p) <= 8]
        if r < len(REGIONS) - 1:                                   # (2.1.1: melodies; chords only for the last boss)
            mel = [p for p in pool if all(len(st) == 1 for st in p)]
            pool = mel + [[[max(st)] for st in p] for p in pool if p not in mel]
        if len(pool) < BOSS_N[r]:
            raise SystemExit(f"region {r}: {len(pool)} phrases for its boss")
        sel = sorted(pool[:BOSS_N[r]], key=len)                    # (short ones first)
        ph.append(sel)
    o.append("typedef struct { uint8_t n; uint32_t k[8]; } is_ph_t;   /* a phrase: its steps (the keys together) */")
    o.append("static const uint8_t IS_BOSS_N[IS_NREGION] = {" + ", ".join(str(len(p)) for p in ph) + "};")
    o.append("static const is_ph_t IS_BOSS_PH[IS_NREGION][8] = {")
    for p in ph:
        rows_ = []
        for st in p:
            ks = [sum(1 << k for k in step) for step in st] + [0] * (8 - len(st))
            rows_.append("{%d, {%s}}" % (len(st), ", ".join(hex(x) + "u" for x in ks)))
        o.append("    {" + ", ".join(rows_) + "},")
    o.append("};")
    (out / "mm_isle.h").write_text("\n".join(o) + "\n")
    nl = sum(len(R["locks"]) for R in rooms)
    ne = sum(len(R["enemies"]) for R in rooms)
    print(f"mm_isle: {len(rooms)} screens, {nl} birds, {ne} wrong notes, "
          f"{sum(1 for R in rooms if R['obst'])} lines of miaors -> {out}")
    return rooms


def show(rooms):
    CH = {FLOOR: ' ', WALL: '#', BLOCK: 'o', WATER: '~', FLOWER: ',', LOCK: 'B', OBST: '=', DOOR: 'D', BGATE: 'G', BOSS: 'X'}
    for i, R in enumerate(rooms):
        print(f"--- {i} region {R['region']} level {R['level']} in {R['side_in']} out {R['side_out']} "
              f"obst {R['obst']} boss {R['boss']} en {R['enemies']}")
        for y in range(H):
            row = ''.join(CH[v] for v in R["t"][y])
            for (x, yy, lo, hi, ax) in R["enemies"]:
                if yy == y:
                    row = row[:x] + 'e' + row[x + 1:]
            print("   " + row)


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    r = main(sys.argv[1] if len(sys.argv) > 1 else "build/gen")
    if len(sys.argv) > 2:
        show(r)
