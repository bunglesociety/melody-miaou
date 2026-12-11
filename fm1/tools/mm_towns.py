#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: towns 4..30, built by search and kept only when they pass tools/mm_world.py's check.
Each try: a height map (one or two mountains of terraces out of the sea; two islands when a fish must carry the cat),
a few ladders and ivies, the links its miaors need (a fish over the sea, a ladder or a turning slab over a rift, birds
from summit to summit, a dark passage); the start on a quay, the star on the highest top. Kept if the star is reached,
every link is needed (none can be gone round), and there are enough steps that are needed too for its gates; scored on
the way's length, the turns of the town it asks, the climbs it uses. The gates go on needed steps, in the order the
way meets them. Then houses (plaster, doors, windows) on the faces seen.
Writes tools/mm_towns.json (fixed seeds: the same towns every time).
    tools/mm_towns.py [FIRST LAST]"""
import json
import random
import sys
from pathlib import Path

import mm_album
import mm_world
from mm_world import FN, FISH, LADDER, BIRDS, PLATE, LANTERN, Town

OUT = Path(__file__).resolve().parent / "mm_towns.json"

NAMES = {4: "LA VIGIE", 5: "LES LAVOIRS", 6: "LE GRAND ROCHER",
         7: "LES QUAIS", 8: "LES FILETS", 9: "LA CRIEE", 10: "LES BARQUES", 11: "LA CAPITAINERIE", 12: "LA JETEE",
         13: "LE COL", 14: "LES CHALETS", 15: "LA CASCADE GELEE", 16: "LE REFUGE", 17: "LES SAPINS",
         18: "LE SOMMET BLANC",
         19: "LES TERRASSES", 20: "LA SERRE", 21: "LE POTAGER", 22: "LES RUCHES", 23: "LE KIOSQUE", 24: "LA ROSERAIE",
         25: "LES LANTERNES", 26: "LE PONT DES CHATS", 27: "LE MARCHE DE NUIT", 28: "LE CLOCHER",
         29: "LES TOITS D'ARGENT", 30: "LA LUNE"}
LAND = {n: (0 if n <= 6 else 1 if n <= 12 else 2 if n <= 18 else 3 if n <= 24 else 4 if n <= 29 else 5)
        for n in range(1, 31)}
TEACH = {6: FISH, 12: LADDER, 18: BIRDS, 21: PLATE, 24: LANTERN}
# level: W, D, highest, islands, gates, {link kind: count}, turns of the town at least
SPEC = {
    4: (5, 5, 6, 1, 3, {}, 2), 5: (5, 5, 7, 1, 3, {}, 2), 6: (5, 5, 7, 1, 4, {}, 3),
    7: (6, 5, 5, 2, 3, {FISH: 1}, 2), 8: (6, 5, 6, 2, 2, {FISH: 1}, 2), 9: (5, 6, 7, 1, 3, {}, 3),
    10: (6, 6, 6, 2, 3, {FISH: 1}, 3), 11: (6, 6, 7, 2, 3, {FISH: 1}, 3), 12: (6, 6, 7, 2, 4, {FISH: 1}, 3),
    13: (5, 6, 7, 1, 3, {LADDER: 1}, 2), 14: (6, 6, 7, 2, 2, {LADDER: 1, FISH: 1}, 3),
    15: (5, 6, 8, 1, 3, {LADDER: 1}, 3), 16: (6, 6, 8, 2, 3, {LADDER: 1, FISH: 1}, 3),
    17: (6, 6, 8, 1, 3, {LADDER: 2}, 3), 18: (6, 6, 8, 2, 4, {LADDER: 1, FISH: 1}, 4),
    19: (6, 6, 8, 1, 2, {BIRDS: 1}, 3), 20: (6, 6, 8, 1, 3, {BIRDS: 1, LADDER: 1}, 3),
    21: (6, 6, 8, 2, 3, {BIRDS: 1, FISH: 1}, 3), 22: (6, 6, 8, 1, 3, {PLATE: 1, BIRDS: 1}, 3),
    23: (6, 6, 9, 2, 3, {PLATE: 1, FISH: 1}, 4), 24: (6, 6, 9, 1, 4, {PLATE: 1, BIRDS: 1, LADDER: 1}, 4),
    25: (6, 6, 8, 1, 2, {LANTERN: 1}, 3), 26: (6, 6, 8, 2, 3, {LANTERN: 1, FISH: 1}, 3),
    27: (6, 6, 9, 1, 3, {LANTERN: 2, LADDER: 1}, 4), 28: (6, 6, 9, 1, 3, {LANTERN: 1, BIRDS: 1}, 4),
    29: (6, 6, 9, 2, 4, {LANTERN: 2, PLATE: 1, FISH: 1}, 4),
    30: (6, 6, 9, 2, 6, {FISH: 1, LADDER: 1, BIRDS: 1, PLATE: 1, LANTERN: 1}, 4),
}


def heights(rng, W, D, top, islands):
    hm = [[0] * W for _ in range(D)]
    if islands == 2:
        split = rng.randrange(2, W - 2)                              # a sea column parts them (or two)
        wide = 1 + (rng.random() < 0.4 and split < W - 3)
        parts = [(0, split), (split + wide, W)]
    else:
        parts = [(0, W)]
    for pi, (x0, x1) in enumerate(parts):
        peaks = 1 + (rng.random() < 0.6)
        for _ in range(peaks):
            px, pz = rng.randrange(x0, x1), rng.randrange(1, D - 1)
            ph = top if pi == len(parts) - 1 else max(3, top - rng.randrange(1, 4))
            ph = ph if _ == 0 else max(3, ph - rng.randrange(1, 3))
            step = rng.choice([1, 2, 2, 3])
            for z in range(D):
                for x in range(x0, x1):
                    d = max(abs(x - px), abs(z - pz))
                    h = ph - d * step + (rng.random() < 0.25) * rng.choice([-1, 1])
                    hm[z][x] = max(hm[z][x], max(1, min(top, h)))
        for z in range(D):                                           # some sea around
            for x in range(x0, x1):
                edge = z in (0, D - 1) or x in (x0, x1 - 1)
                if edge and hm[z][x] <= 1 and rng.random() < 0.35:
                    hm[z][x] = 0
    return hm


def climbs_possible(T):
    out = []
    for z in range(T.D):
        for x in range(T.W):
            top = T.hm[z][x]
            for f, (dx, dz) in enumerate(FN):
                fx, fz = x + dx, z + dz
                if not (0 <= fx < T.W and 0 <= fz < T.D):
                    continue
                fh = T.hm[fz][fx]
                if fh >= 1 and top > fh:
                    out.append((x, z, f, fh, top - 1, 'ladder' if (top - fh) <= 2 else 'vine'))
    return out


def links_possible(T, kind):
    out = []
    for z in range(T.D):
        for x in range(T.W):
            h = T.hm[z][x]
            for (dx, dz) in ((1, 0), (0, 1)):
                for d in (1, 2, 3):
                    bx, bz = x + dx * d, z + dz * d
                    if 0 <= bx < T.W and 0 <= bz < T.D and T.link_ok(kind, (x, z), (bx, bz), h):
                        out.append((kind, (x, z), (bx, bz), h))
    return out


def turns(T):
    """the least turns of the town (quarters) on a way to the star: states (cell, view)"""
    L = T.L
    E = T.edges()
    AX = [(1, 0), (0, 1), (-1, 0), (0, -1)]
    s = (tuple(L["start"]), 0)
    import heapq
    best = {s: 0}
    hq = [(0, 0, s)]
    while hq:
        c, moves, (p, v) = heapq.heappop(hq)
        if p == tuple(L["star"]):
            return c, moves
        if c > best.get((p, v), 99):
            continue
        nxt = [((p, (v + 1) % 4), 1, 0), ((p, (v + 3) % 4), 1, 0)]
        for q, w in E.get(p, []):
            if w[0] == 'c':
                (x, z, f, y0, y1, k) = L["climbs"][w[1]]
                if f == v:
                    nxt.append(((q, v), 0, 1))
            else:
                dx, dz = (q[0] > p[0]) - (q[0] < p[0]), (q[1] > p[1]) - (q[1] < p[1])
                if (dx, dz) in (AX[v], (-AX[v][0], -AX[v][1])):
                    nxt.append(((q, v), 0, 1))
        for st, dc, dm in nxt:
            if c + dc < best.get(st, 99):
                best[st] = c + dc
                heapq.heappush(hq, (c + dc, moves + dm, st))
    return 99, 0


def houses(rng, T, L):
    used = {(c[0], c[1], c[2]) for c in L["climbs"]}
    cand = []
    for z in range(T.D):
        for x in range(T.W):
            for y in range(1, T.hm[z][x]):
                for f, (dx, dz) in enumerate(FN):
                    if (x, z, f) in used or T.solid(x + dx, y, z + dz):
                        continue
                    if y == T.hm[z][x] - 1 and not T.stand(x, z, y + 1):
                        continue
                    cand.append((x, y, z, f))
    rng.shuffle(cand)
    out, taken = [], set()
    for (x, y, z, f) in cand:
        if (x, y, z) in taken:
            continue
        out.append((x, y, z, rng.choice("mlybw"), f, rng.choice(["win", "win", "door"])))
        taken.add((x, y, z))
        if len(out) >= rng.randrange(5, 9):
            break
    return out


def attempt(rng, n, spec=None):
    W, D, top, isl, ngate, need, tmin = spec or SPEC[n]
    hm = heights(rng, W, D, top, isl)
    L = dict(name=NAMES[n], land=LAND[n], teach=TEACH.get(n, 0), music=None, hm=hm, houses=[], climbs=[],
             gates=[], links=[], start=None, star=None)
    T = Town(L)
    cl = climbs_possible(T)
    rng.shuffle(cl)
    L["climbs"] = []
    faces = set()
    for c in cl[:rng.randrange(3, 3 + max(3, top))]:
        if (c[0], c[1]) not in faces:                                    # (one climb a column)
            L["climbs"].append(c)
            faces.add((c[0], c[1]))
    for kind, cnt in need.items():
        pos = links_possible(T, kind)
        if len(pos) < cnt:
            return None
        rng.shuffle(pos)
        L["links"] += pos[:cnt]
    cells = [(x, z, T.hm[z][x]) for z in range(D) for x in range(W) if T.hm[z][x] >= 1]
    quays = [c for c in cells if c[2] == 1]
    if not quays:
        return None
    if isl == 2:                                                         # (start on the first island)
        quays = [c for c in quays if c[0] < W // 2] or quays
    L["start"] = rng.choice(quays)
    tops = [c for c in cells if c[2] == max(cc[2] for cc in cells) and T.stand(*c)]
    L["star"] = rng.choice(tops)
    R = T.reach()
    if L["star"] not in R:
        return None
    for k in range(len(L["links"])):                                     # every link needed
        if L["star"] in T.reach({('l', k)}):
            return None
    # the gates: steps every way needs, met in order
    E = T.edges()
    steps = set()
    for p, lst in E.items():
        for q, w in lst:
            if w == ('w',) and p < q:
                steps.add((p, q))
    need_steps = []
    for (p, q) in steps:
        L["gates"] = [((p[0], p[1]), (q[0], q[1]), p[2])]
        if L["star"] not in T.reach({('g', 0)}):
            need_steps.append(((p[0], p[1]), (q[0], q[1]), p[2]))
    L["gates"] = []
    if len(need_steps) < ngate:
        return None
    rng.shuffle(need_steps)
    # spaced out: not two on the same cell
    chosen = []
    for g in need_steps:
        if all({g[0], g[1]}.isdisjoint({c[0], c[1]}) for c in chosen):
            chosen.append(g)
        if len(chosen) == ngate:
            break
    if len(chosen) < ngate:
        return None
    L["gates"] = chosen
    path = T.route()
    order = [w[1] for w in path if w[0] == 'g']
    if len(order) != ngate:
        return None
    L["gates"] = [chosen[i] for i in order]
    # the climbs nobody uses: off
    used = {w[1] for w in path if w[0] == 'c'}
    L["climbs"] = [c for i, c in enumerate(L["climbs"]) if i in used or rng.random() < 0.3]
    if L["star"] not in T.reach():
        return None
    tn, moves = turns(T)
    if tn < tmin or tn > tmin + 4:
        return None
    nclimb = sum(1 for w in T.route() if w[0] == 'c')
    L["houses"] = houses(rng, T, L)
    try:
        mm_world.check(L, n - 1)
    except AssertionError:
        return None
    score = nclimb * 2 + min(moves, 40) * 0.3 - abs(moves - (14 + n)) * 0.2 - abs(tn - tmin - 1) * 1.5
    return score, L


def build(first, last):
    old = json.loads(OUT.read_text()) if OUT.exists() else []
    towns = {L["num"]: L for L in old}
    for n in range(first, last + 1):
        rng = random.Random(1000 + n)
        best = None
        tries = 0
        spec = SPEC[n]
        while best is None:
            budget = tries + 150000
            while tries < budget and (best is None or tries < 6000):
                tries += 1
                r = attempt(rng, n, spec)
                if r and (best is None or r[0] > best[0]):
                    best = r
            if best is None:                                             # too hard: one link less (the oldest kind)
                W, D, top, isl, ngate, need, tmin = spec
                if not need:
                    raise SystemExit(f"town {n}: none found")
                k = min(need)
                need = dict(need)
                need[k] -= 1
                if not need[k]:
                    del need[k]
                spec = (W, D, top, isl, ngate, need, max(2, tmin - 1))
                print(f"   town {n}: easier: {need}")
        L = best[1]
        L["num"] = n
        L["music"] = mm_album.music_name(n)
        towns[n] = L
        T = Town(L)
        print(f"{n:2d} {L['name']:20s} score {best[0]:5.1f}  turns {turns(T)}  gates {len(L['gates'])} "
              f"links {[mm_world.MIAOR[k[0]] for k in L['links']]}  tries {tries}")
    OUT.write_text(json.dumps([towns[k] for k in sorted(towns)], indent=1))


if __name__ == "__main__":
    a = int(sys.argv[1]) if len(sys.argv) > 1 else 4
    b = int(sys.argv[2]) if len(sys.argv) > 2 else 30
    build(a, b)
