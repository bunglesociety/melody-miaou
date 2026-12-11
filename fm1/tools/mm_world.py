#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the 30 towns (mountains of blocks out of the sea) and their check.

A town: W x D columns (6 x 6 at most), a height map (blocks from the sea up; 0 = the sea), houses (plaster blocks:
x y z colour, the face that shows a door or windows), climbs (a ladder or ivy on face F of the column x z, blocks y0..y1),
gates (between two cells side by side at height h; in the order they are met: gate k sings gate k of the music), links
(the miaors' ways: kind, cell a, cell b, height h, along one axis; closed until the miaor is played there), the start and
the star (x z h), its landscape (0 the islands .. 5 the moon), its music (music/NAME.mid) and the miaor it teaches.
Faces and views: 0 -z (seen from the front, view 0), 1 +x (view 1), 2 +z (view 2), 3 -x (view 3).
The links: 1 FISH (a fish carries the cat over the sea, quay to quay, h 1), 2 LADDER (a ladder over a rift, 2 apart),
3 BIRDS (the birds carry him summit to summit, 2..3 apart, h 3 or more), 4 PLATE (a turning slab over a rift, 2 apart),
5 LANTERN (a dark passage between two cells side by side).
Checked: the start and the star stand, the star is reached with everything open, and closing any one gate or link
leaves it out of reach (none can be gone round).
Levels 1..3: drawn by hand (with Theo); 4..30: tools/mm_towns.py (tools/mm_towns.json)."""
import json
from pathlib import Path

FN = [(0, -1), (1, 0), (0, 1), (-1, 0)]
FISH, LADDER, BIRDS, PLATE, LANTERN = 1, 2, 3, 4, 5
MIAOR = ["", "POISSON", "ECHELLE", "OISEAUX", "ACCORD", "LANTERNE"]

HAND = [
    dict(name="LES TOITS BLEUS", land=0, teach=0, music="iles-1",
         hm=[[1, 1, 1, 1, 1],
             [0, 3, 3, 3, 1],
             [0, 5, 6, 3, 1],
             [0, 3, 3, 3, 0],
             [0, 0, 0, 0, 0]],
         houses=[(1, 1, 1, 'm', 0, 'win'), (2, 1, 1, 'y', 0, 'door'), (3, 2, 1, 'b', 0, 'win'),
                 (1, 2, 3, 'l', 2, 'door'), (2, 4, 2, 'w', 0, 'win'), (1, 3, 2, 'y', 3, 'win')],
         climbs=[(3, 2, 1, 1, 2, 'ladder'), (1, 2, 2, 3, 4, 'vine'), (2, 2, 3, 5, 5, 'ladder')],
         gates=[((2, 0), (3, 0), 1), ((3, 3), (2, 3), 3)], links=[],
         start=(0, 0, 1), star=(2, 2, 6)),
    dict(name="LA GOUTTIERE", land=0, teach=0, music="iles-2",
         hm=[[1, 1, 1, 1, 1],
             [0, 4, 4, 2, 1],
             [0, 4, 7, 4, 0],
             [0, 2, 4, 4, 0],
             [0, 0, 0, 0, 0]],
         houses=[(1, 2, 1, 'b', 0, 'win'), (2, 3, 1, 'y', 0, 'door'), (3, 1, 1, 'm', 0, 'win'),
                 (3, 3, 2, 'l', 1, 'win'), (1, 1, 3, 'y', 2, 'door'), (2, 5, 2, 'm', 0, 'win'),
                 (2, 3, 3, 'b', 2, 'win')],
         climbs=[(3, 1, 1, 1, 1, 'ladder'), (3, 2, 0, 2, 3, 'ladder'), (2, 2, 2, 4, 6, 'vine')],
         gates=[((1, 0), (2, 0), 1), ((3, 2), (3, 3), 4), ((3, 3), (2, 3), 4)], links=[],
         start=(0, 0, 1), star=(2, 2, 7)),
    dict(name="LE PIGEONNIER", land=0, teach=0, music="iles-3",
         hm=[[1, 1, 1, 1, 0],
             [0, 3, 3, 3, 0],
             [0, 5, 8, 4, 0],
             [0, 5, 5, 3, 0],
             [0, 0, 0, 0, 0]],
         houses=[(1, 1, 1, 'l', 0, 'door'), (2, 2, 1, 'w', 0, 'win'), (3, 2, 1, 'y', 1, 'win'),
                 (1, 3, 2, 'm', 3, 'win'), (2, 6, 2, 'y', 0, 'win'), (1, 3, 3, 'b', 2, 'door'),
                 (2, 4, 3, 'l', 2, 'win'), (3, 3, 2, 'm', 1, 'win')],
         climbs=[(3, 1, 0, 1, 2, 'ladder'), (1, 2, 0, 3, 4, 'vine'), (2, 2, 2, 5, 7, 'ladder')],
         gates=[((1, 0), (2, 0), 1), ((2, 1), (1, 1), 3), ((1, 2), (1, 3), 5)], links=[],
         start=(0, 0, 1), star=(2, 2, 8)),
]


def load():
    p = Path(__file__).resolve().parent / "mm_towns.json"
    gen = json.loads(p.read_text()) if p.exists() else []
    out = list(HAND)
    for L in gen:
        L = dict(L)
        for k in ("start", "star"):
            L[k] = tuple(L[k])
        L["houses"] = [tuple(h) for h in L["houses"]]
        L["climbs"] = [tuple(c) for c in L["climbs"]]
        L["gates"] = [(tuple(a), tuple(b), h) for (a, b, h) in L["gates"]]
        L["links"] = [(k, tuple(a), tuple(b), h) for (k, a, b, h) in L["links"]]
        out.append(L)
    return out


class Town:
    """the town's ways: its cells, its steps, its climbs, its gates and links"""

    def __init__(self, L):
        self.L = L
        self.hm = L["hm"]
        self.D, self.W = len(self.hm), len(self.hm[0])

    def solid(self, x, y, z):
        return 0 <= x < self.W and 0 <= z < self.D and 0 <= y < self.hm[z][x]

    def stand(self, x, z, h):
        return 0 <= x < self.W and 0 <= z < self.D and h >= 1 and self.solid(x, h - 1, z) and not self.solid(x, h, z)

    def climb_ends(self, c):
        (x, z, f, y0, y1, kind) = c
        return (x + FN[f][0], z + FN[f][1], y0), (x, z, y1 + 1)

    def link_ok(self, kind, a, b, h):
        (ax, az), (bx, bz) = a, b
        if (ax != bx) == (az != bz):
            return False
        d = abs(bx - ax) + abs(bz - az)
        if not (self.stand(ax, az, h) and self.stand(bx, bz, h)):
            return False
        sx, sz = (bx > ax) - (bx < ax), (bz > az) - (bz < az)
        mid = [self.hm[az + sz * k][ax + sx * k] for k in range(1, d)]
        if kind == FISH:
            return h == 1 and d >= 2 and all(m == 0 for m in mid)
        if kind in (LADDER, PLATE):
            return h >= 2 and d == 2 and all(1 <= m < h for m in mid)
        if kind == BIRDS:
            return h >= 3 and 2 <= d <= 3 and all(m < h - 1 for m in mid)
        if kind == LANTERN:
            return d == 1
        return False

    def edges(self, closed=()):
        """{cell: [(next cell, what)]}: what = ('w',) a step, ('c', i) a climb, ('g', i) a gate, ('l', i) a link"""
        gates = {frozenset((a, b, h)): i for i, (a, b, h) in enumerate(self.L["gates"])}
        E = {}

        def add(p, q, what):
            E.setdefault(p, []).append((q, what))
            E.setdefault(q, []).append((p, what))
        for z in range(self.D):
            for x in range(self.W):
                for h in range(1, 12):
                    if not self.stand(x, z, h):
                        continue
                    for (dx, dz) in ((1, 0), (0, 1)):
                        if self.stand(x + dx, z + dz, h):
                            g = gates.get(frozenset(((x, z), (x + dx, z + dz), h)))
                            dark = [i for i, (k, a, b, hh) in enumerate(self.L["links"]) if k == LANTERN and hh == h
                                    and {a, b} == {(x, z), (x + dx, z + dz)}]
                            if g is not None:
                                if ('g', g) not in closed:
                                    add((x, z, h), (x + dx, z + dz, h), ('g', g))
                            elif dark:
                                if ('l', dark[0]) not in closed:
                                    add((x, z, h), (x + dx, z + dz, h), ('l', dark[0]))
                            else:
                                add((x, z, h), (x + dx, z + dz, h), ('w',))
        for i, c in enumerate(self.L["climbs"]):
            a, b = self.climb_ends(c)
            add(a, b, ('c', i))
        for i, (k, a, b, h) in enumerate(self.L["links"]):
            if k != LANTERN and ('l', i) not in closed:
                add((a[0], a[1], h), (b[0], b[1], h), ('l', i))
        return E

    def reach(self, closed=()):
        E = self.edges(closed)
        s = tuple(self.L["start"])
        seen, st = {s}, [s]
        while st:
            p = st.pop()
            for q, _ in E.get(p, []):
                if q not in seen:
                    seen.add(q)
                    st.append(q)
        return seen

    def route(self):
        """the order the gates and links are met on a shortest way (cell steps), all open"""
        E = self.edges()
        s, t = tuple(self.L["start"]), tuple(self.L["star"])
        prev, q = {s: None}, [s]
        for p in q:
            for n, w in E.get(p, []):
                if n not in prev:
                    prev[n] = (p, w)
                    q.append(n)
        path, p = [], t
        while prev.get(p):
            p, w = prev[p]
            path.append(w)
        return list(reversed(path))


def check(L, i):
    T = Town(L)
    W, D = T.W, T.D
    assert W <= 6 and D <= 6 and max(max(r) for r in L["hm"]) <= 10, f"level {i + 1}: too big"
    for (x, y, z, c, f, deco) in L["houses"]:
        assert y < L["hm"][z][x], f"level {i + 1}: house {(x, y, z)} outside the rock"
        nx, nz = FN[f]
        assert not T.solid(x + nx, y, z + nz), f"level {i + 1}: house {(x, y, z)}: its {deco} faces rock"
    for k, (a, b, h) in enumerate(L["gates"]):
        assert abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1, f"level {i + 1}: gate {k}"
        assert T.stand(*a, h) and T.stand(*b, h), f"level {i + 1}: gate {k} not on a path"
    for k, (kind, a, b, h) in enumerate(L["links"]):
        assert T.link_ok(kind, a, b, h), f"level {i + 1}: link {k} {MIAOR[kind]} {a}-{b} h{h}"
    for c in L["climbs"]:
        (x, z, f, y0, y1, kind) = c
        (fx, fz, fh), (tx, tz, th) = T.climb_ends(c)
        for y in range(y0, y1 + 1):
            assert T.solid(x, y, z), f"level {i + 1}: climb on air {(x, y, z)}"
        assert not any(T.solid(fx, y, fz) for y in range(y0, y1 + 1)), f"level {i + 1}: climb behind rock"
        assert T.stand(fx, fz, fh), f"level {i + 1}: climb {(x, z, f)}: no foot at {(fx, fz, fh)}"
        assert T.stand(tx, tz, th), f"level {i + 1}: climb {(x, z, f)}: no top at {(tx, tz, th)}"
    assert T.stand(*L["start"]), f"level {i + 1}: start"
    assert T.stand(*L["star"]), f"level {i + 1}: star"
    assert tuple(L["star"]) in T.reach(), f"level {i + 1}: no way to the star"
    for k in range(len(L["gates"])):
        assert tuple(L["star"]) not in T.reach({('g', k)}), f"level {i + 1}: a way around gate {k}"
    for k in range(len(L["links"])):
        assert tuple(L["star"]) not in T.reach({('l', k)}), f"level {i + 1}: a way around link {k}"
    order = [w for w in T.route() if w[0] == 'g']
    assert order == [('g', k) for k in range(len(L["gates"]))], f"level {i + 1}: gates met in the order {order}"
    return True


LEVELS = load()

if __name__ == '__main__':
    for i, L in enumerate(LEVELS):
        print(i + 1, L['name'], check(L, i))
