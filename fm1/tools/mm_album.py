#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the music of the 30 towns, taken from Alexis Arakis's album "Evolving still frame"
(music/album/evolving-still-frame.json: its 2470 notes, in seconds, on 5 layers, from his Amorph patch).

Each landscape takes a passage of the album, in order (the album goes from the white keys to the flats, then to the
black keys, as the game does):
    LES ILES          0:03 to 1:10   the circle of fifths of the opening, white keys
    LE PORT           1:10 to 2:20   its continuation (the gates "same tune, other colour": its relative minor)
    LA MONTAGNE       2:20 to 5:00   the solo melody, pentatonic, a fifth down (on the white keys)
    LES JARDINS       5:00 to 6:40   the ensemble in G, its F sharp the first black key, its chords
    LA VILLE DE NUIT  6:40 to 10:00  the violins in G minor, the Balade in F: the flats
    LA LUNE           13:40 to end   Focus on life: the black keys
The line: the top note of each onset (the melody layers), cut into phrases (a fixed length on the steady stream of the
opening, at the rests elsewhere). Each level takes the next phrases, one a gate (two for "question, answer"; the
relative minor is made for "same tune, other colour"), then one for the star; its arrangement: the harmony of the album
under those phrases (4 bars: each bar's lowest note and its main notes), played by the landscape's wood and mallets.
Writes music/NAME.mid (the rules: tools/mm_music.py), one a level, in the order of tools/mm_world.py.
    tools/mm_album.py [OUTDIR]"""
import json
import sys
from pathlib import Path

import mm_music

ROOT = Path(__file__).resolve().parent.parent
WHITE = {0, 2, 4, 5, 7, 9, 11}

# the gates of each level (R repeat, F finish the phrase, C same tune other colour, Q question answer, A chord, O by ear)
# 2.1: a child repeats, he does not guess harmony: only R (repeat) and, from the gardens, A (keys together)
KINDS = ["RR", "RRR", "RRR", "RRR", "RRR", "RRRR",
         "RRR", "RR", "RRR", "RRR", "RRR", "RRRR",
         "RRR", "RR", "RRR", "RRR", "RRR", "RRRR",
         "RA", "ARA", "RAR", "AAR", "ARA", "ARAR",
         "RA", "ARA", "RAA", "ARA", "ARAA",
         "RARARA"]
# the first gates: one note, then two, then three (one learns by doing: no words needed)
FIRST_LEN = {1: {0: 1, 1: 2}, 2: {0: 2, 1: 3, 2: 3}}
MARK = {"F": "FIN", "C": "COULEUR", "Q": "QUESTION", "A": "ACCORD", "O": "OREILLE"}

# 2.4: each land a genre of the island: calypso, ska, rocksteady, one drop, dub, space dub
# 2.2.7: every landscape on the white keys (G -> C, G minor -> A minor, the black keys -> C), so the styles' chords,
# the birds, the bosses and the music always agree (from the gardens on, they clashed)
# the landscapes: their passage (s), the layers of the melody, the cut (a fixed phrase length, or the rest that parts
# them, s), the transposition, the beat (s), the tonic (pitch class, after the transposition), the white keys only,
# their sounds: [bass, middle, top] "NAME : ENGINE PRESET"
LANDS = [
    dict(name="iles", levels=range(1, 7), win=(3.5, 70), layers=(2,), cut=("fixed", None), shift=0, beat=0.925,
         tonic=9, white=True, bpm=108, genre="calypso", sounds=["BASSE : LOFI MM BASSE", "STEEL : LOFI MM CLOCHE", "BRUIT : LOFI MM BRUIT"]),
    dict(name="port", levels=range(7, 13), win=(70, 140), layers=(2, 3), cut=("fixed", None), shift=0, beat=0.925,
         tonic=0, white=True, bpm=116, genre="ska", sounds=["BASSE : LOFI MM BASSE P", "SKANK : LOFI MM FIN", "BRUIT : LOFI MM BRUIT"]),
    dict(name="montagne", levels=range(13, 19), win=(140, 300), layers=(3,), cut=("gap", 1.6), shift=-7, beat=0.42,
         tonic=9, white=True, bpm=80, genre="rocksteady", sounds=["BASSE : LOFI MM BASSE", "SKANK : LOFI MM FIN", "BRUIT : LOFI MM BRUIT"]),
    dict(name="jardins", levels=range(19, 25), win=(300, 400), layers=(2, 3), cut=("gap", 0.9), shift=5, beat=0.925,
         tonic=0, white=True, bpm=78, genre="onedrop", sounds=["BASSE : LOFI MM BASSE", "SKANK : LOFI MM FIN", "BRUIT : LOFI MM BRUIT"]),
    dict(name="nuit", levels=range(25, 30), win=(430, 600), layers=(2, 3), cut=("gap", 1.6), shift=2, beat=0.675,
         tonic=9, white=True, bpm=72, genre="dub", sounds=["BASSE : LOFI MM BASSE P", "SKANK : LOFI MM FIN", "BRUIT : LOFI MM BRUIT"]),
    dict(name="lune", levels=range(30, 31), win=(820, 1006), layers=(0,), cut=("gap", 1.0), shift=6, beat=0.625,
         tonic=0, white=True, bpm=66, genre="spacedub", sounds=["BASSE : LOFI MM BASSE", "ECHO : LOFI MM CLOCHE", "BRUIT : LOFI MM BRUIT"]),
]
# the layers' levels (CC 7), measured by the robot alone, each about 5 dB under the tune (tools/mm_balance.py)
LEVELS_FILE = ROOT / "music" / "album" / "levels.json"
LEVELS = json.loads(LEVELS_FILE.read_text()) if LEVELS_FILE.exists() else {}


def music_name(n):
    land = next(L for L in LANDS if n in L["levels"])
    return f"{land['name']}-{n - land['levels'][0] + 1}"


def album():
    d = json.loads((ROOT / "music" / "album" / "evolving-still-frame.json").read_text())
    return [tuple(n) for n in d["notes"]]


def line(notes, a, b, layers):
    """[(t, [notes together])]: each onset (notes within 80 ms) of the layers"""
    w = sorted(n for n in notes if a <= n[0] < b and n[4] in layers)
    out, i = [], 0
    while i < len(w):
        j = i
        while j + 1 < len(w) and w[j + 1][0] - w[i][0] < 0.08:
            j += 1
        out.append((w[i][0], sorted({n[1] for n in w[i:j + 1]})))
        i = j + 1
    return out


def fit(ns, shift):
    """notes into F3..G5 (53..79) by octaves, after the transposition"""
    ns = [n + shift for n in ns]
    while max(ns) > 79:
        ns = [n - 12 for n in ns]
    while min(ns) < 53:
        ns = [n + 12 for n in ns]
    return ns if max(ns) <= 79 else None


class Stream:
    """the landscape's line: phrases taken one after the other"""

    def __init__(self, land, notes):
        self.L = land
        self.notes = notes
        self.ln = line(notes, *land["win"], land["layers"])
        self.i = 0                                                  # (the melody's place in the line)
        self.ci = 0                                                 # (the chords')
        self.recent = []                                            # (the last phrases taken: not again so soon)

    def ok(self, ns):
        return ns and (not self.L["white"] or all(n % 12 in WHITE for n in ns))

    def phrase(self, n, want=None, chord=False, depth=0):
        """the next phrase of n steps (n notes; chord: n chords of 2..3 notes), within a run of the line (no rest of
        the cut inside); want: its last note's pitch class (else any)"""
        ln, kind, gap = self.ln, self.L["cut"][0], self.L["cut"][1]
        start = self.ci if chord else self.i
        for want_now in ([want, None] if want is not None else [None]):
            for j in range(start, len(ln)):
                steps, k = [], j
                while k < len(ln) and len(steps) < n:
                    if kind == "gap" and not chord and steps and ln[k][0] - ln[k - 1][0] >= gap:
                        break
                    ns = ln[k][1]
                    if chord:
                        v = self.voice(ns)
                        if len(v) >= 2:
                            steps.append((ln[k][0], v))
                    else:
                        steps.append((ln[k][0], [ns[-1]]))
                    k += 1
                if len(steps) != n:
                    continue
                flat = fit([x for _, ns in steps for x in ns], self.L["shift"])
                if not self.ok(flat) or (want_now is not None and flat[-1] % 12 != want_now):
                    continue
                if not chord and n > 1 and len(set(flat)) < 2:
                    continue
                sig = tuple(flat)
                if sig in self.recent:
                    continue
                out, p = [], 0
                for t, ns in steps:
                    out.append((t, flat[p:p + len(ns)]))
                    p += len(ns)
                if chord:
                    self.ci = k
                else:
                    self.i = k
                self.recent = (self.recent + [sig])[-16:]
                return out
        if depth == 0 and start:
            if chord:
                self.ci = 0                                         # (the passage is spent: from its start again)
            else:
                self.i = 0
            return self.phrase(n, want, chord, 1)
        if chord:                                                   # (no chords here: two notes of the line, apart)
            ph = self.phrase(2 * n, None, False, 2)
            out = []
            for k in range(n):
                a, b = ph[2 * k][1][0], ph[2 * k + 1][1][0]
                if a == b:
                    b = a + 4 if a + 4 <= 26 + 53 else a - 3
                out.append((ph[2 * k][0], sorted({a, b})))
            return out
        if n > 3:
            return self.phrase(n - 1, want, chord, 2)
        if self.recent:
            self.recent = []
            return self.phrase(n, want, chord, 2)
        raise SystemExit(f"{self.L['name']}: no phrase of {n} notes")

    def voice(self, ns):
        """a chord of the album, made playable: its 2..3 highest different pitch classes, close"""
        pcs = []
        for x in sorted(ns, reverse=True):
            if x % 12 not in [p % 12 for p in pcs]:
                pcs.append(x)
            if len(pcs) == 3:
                break
        pcs = sorted(pcs)
        while pcs[-1] - pcs[0] > 12:                                # (within an octave)
            pcs[-1] -= 12
            pcs = sorted(pcs)
        return sorted(set(pcs))


def relative_minor(ph, land, notes):
    """the same tune two steps lower in its scale (C major -> A minor: white keys stay white)"""
    if land["white"]:
        scale = sorted(WHITE)
    else:                                                           # (the passage's own scale: its 7 main notes)
        cnt = {}
        for n in notes:
            if land["win"][0] <= n[0] < land["win"][1]:
                cnt[(n[1] + land["shift"]) % 12] = cnt.get((n[1] + land["shift"]) % 12, 0) + 1
        scale = sorted(p for p, _ in sorted(cnt.items(), key=lambda x: -x[1])[:7])
    out = []
    for t, ns in ph:
        m = []
        for n in ns:
            pc, octv = n % 12, n // 12
            ns_ = len(scale)
            i = scale.index(pc) if pc in scale else min(range(ns_), key=lambda k: abs(scale[k] - pc))
            j = i - 2
            o = octv + (j // ns_)
            m.append(o * 12 + scale[j % ns_])
        out.append((t, m))
    flat = fit([x for _, ns in out for x in ns], 0)
    p, res = 0, []
    for t, ns in out:
        res.append((t, flat[p:p + len(ns)]))
        p += len(ns)
    return res


def rhythm(ph, bpm):
    """each step's length in eighths of the level's tempo, from the album's time (1..4)"""
    e = 30 / bpm
    out = []
    for k, (t, ns) in enumerate(ph):
        d = (ph[k + 1][0] - t) if k + 1 < len(ph) else 2 * e
        out.append(max(1, min(4, round(d / e))))
    return out


def harmony(notes, a, b, shift):
    """4 bars: (bass pitch class, [main pitch classes]) under the album from a to b"""
    bars = []
    for k in range(4):
        x0, x1 = a + (b - a) * k / 4, a + (b - a) * (k + 1) / 4
        w = [n for n in notes if n[0] < x1 and n[0] + n[3] > x0]
        if not w:
            bars.append(bars[-1] if bars else (0, [0, 4, 7]))
            continue
        bass = min(w, key=lambda n: n[1])[1]
        wt = {}
        for n in w:
            wt[(n[1] + shift) % 12] = wt.get((n[1] + shift) % 12, 0) + min(n[0] + n[3], x1) - max(n[0], x0)
        bars.append(triad_of(wt, (bass + shift) % 12))
    return bars


# 2.7.3: the bar's chord, one of the key's own triads (C Dm Em F G Am, the white keys): the one the album's notes fit
# best, its bass as a tie-break; before, the lowest note and the loudest ones made clusters (E F B, a bass B under G)
TRIADS = {0: (0, 4, 7), 2: (2, 5, 9), 4: (4, 7, 11), 5: (5, 9, 0), 7: (7, 11, 2), 9: (9, 0, 4)}


def triad_of(wt, bass):
    def score(r):
        t = TRIADS[r]
        return (sum(wt.get(p, 0) for p in t) - 0.5 * sum(v for p, v in wt.items() if p not in t)
                + (0.6 if bass == r else 0.25 if bass in t else 0) * (sum(wt.values()) or 1))
    r = max(TRIADS, key=score)
    return (r, [TRIADS[r][1], TRIADS[r][2]])


def near(pc, lo):
    """the pitch class pc at or above MIDI note lo"""
    return lo + (pc - lo) % 12


def arrangement(land, bars):
    """2.4: the island's reggae. The three layers (beats): the bass, the skank (the chords, on the off-beats), the drums
    (the chip's noise: 36 a kick, 62 a snare, 90 a hat), each land its genre"""
    g = land.get("genre", "onedrop")
    # the bass: (beat, length, which: 0 root, 1 fifth, 2 the octave)
    BASS = {"calypso": [(0, .75, 0), (.75, .75, 1), (1.5, .5, 2), (2, .75, 0), (2.75, .75, 1), (3.5, .5, 2)],
            "ska": [(0, .9, 0), (1, .9, 1), (2, .9, 2), (3, .9, 1)],
            "rocksteady": [(0, 1.5, 0), (1.5, .5, 0), (2, 1, 1), (3, .5, 2), (3.5, .5, 1)],
            "onedrop": [(0, 1, 0), (1.5, .5, 0), (2.5, .5, 1), (3, 1, 0)],
            "dub": [(0, 2, 0), (2.5, .5, 0), (3, 1, 1)],
            "spacedub": [(0, 3, 0), (3.5, .5, 1)]}[g]
    # the skank: (beat, length)
    SKANK = {"calypso": [(0, .5), (.75, .5), (1.5, .5), (2.5, .5), (3, .5)],
             "ska": [(.5, .25), (1.5, .25), (2.5, .25), (3.5, .25)],
             "rocksteady": [(1, .25), (3, .25), (3.5, .25)],
             "onedrop": [(1, .25), (3, .25)],
             "dub": [(1, .25), (3, .5)],
             "spacedub": [(1, 2)]}[g]
    # the drums: (beat, which)
    K, S, H = 36, 62, 90
    DRUMS = {"calypso": [(0, K), (1, S), (1.5, K), (2, K), (2.5, H), (3, S), (3.5, H), (.5, H)],
             "ska": [(0, K), (.5, H), (1, S), (1.5, H), (2, K), (2.5, H), (3, S), (3.5, H)],
             "rocksteady": [(0, K), (.5, H), (1, S), (1.5, H), (2, K), (2.5, H), (3, S), (3.5, H)],
             "onedrop": [(.5, H), (1.5, H), (2, K), (2.5, H), (3.5, H)],
             "dub": [(2, K), (3.5, H), (1.5, H)],
             "spacedub": [(0, K), (3.5, H)]}[g]
    bass, mid, top = [], [], []
    for b, (root, main) in enumerate(bars):
        o = 4 * b
        tones = [root] + main
        r = near(root, 40)
        fifth = near((root + 7) % 12, r + 3)
        for (s, d, w) in BASS:
            n = (r, fifth, r + 12 if r + 12 < 64 else r)[w]
            bass.append((o + s, d, n, 84 if s == 0 else 74))
        ch = sorted(near(p, 60) for p in tones[:3])                     # (the chord: three notes, round middle C)
        for i, (s, d) in enumerate(SKANK):
            for x in ch:
                mid.append((o + s, d, x, 78 if i == 0 else 70))
        for (s, n) in DRUMS:
            top.append((o + s, 0.25, n, 76 if n != H else 60))
    return bass, mid, top


def build(out):
    notes = album()
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for land in LANDS:
        st = Stream(land, notes)
        bpm = land.get("bpm") or round(60 / land["beat"])               # (2.1: each region its tempo)
        while bpm < 60:
            bpm *= 2
        while bpm > 120:
            bpm //= 2
        for n in land["levels"]:
            kinds = KINDS[n - 1]
            plen = 3 if n <= 2 else 4 if n <= 12 else 5 if n <= 24 else 6
            mel, t, gates_t = [], 0.0, []
            span = [1e9, 0]
            for gi, g in enumerate(kinds):
                glen = FIRST_LEN.get(n, {}).get(gi, plen)                       # (the first towns: short ones first)
                if g == "A":
                    ph = st.phrase(2 if n < 21 else 3, chord=True)
                    if n == 19:
                        ph = [(tt, ns[-2:]) for tt, ns in ph]                     # (the first: two notes, a third)
                    parts = [ph]
                elif g == "Q":
                    parts = [st.phrase(plen), st.phrase(plen, want=land["tonic"])]
                elif g == "F":
                    parts = [st.phrase(plen, want=land["tonic"])]
                elif g == "C":
                    ph = st.phrase(plen)
                    parts = [ph, relative_minor(ph, land, notes)]
                else:
                    parts = [st.phrase(glen)]
                for pi, ph in enumerate(parts):
                    span = [min(span[0], ph[0][0]), max(span[1], ph[-1][0])]
                    r = rhythm(ph, bpm)
                    for k, (tt, ns) in enumerate(ph):
                        for x in ns:
                            mel.append((t, r[k] / 2, x, 100, MARK.get(g) if (k == 0 and pi == 0 and x == ns[0]) else None))
                        t += r[k] / 2
                    t += 1.0                                                     # (a quarter rest: the next phrase)
            end = st.phrase(min(plen + 1, 8), want=land["tonic"])                # the star's last phrase
            r = rhythm(end, bpm)
            for k, (tt, ns) in enumerate(end):
                for x in ns:
                    mel.append((t, (r[k] if k + 1 < len(end) else 4) / 2, x, 100, None))
                t += r[k] / 2
            span[1] = max(span[1], end[-1][0])
            starts = sorted({a for (a, d, x, v, m) in mel})                       # (each note: until the next one)
            nxt = {a: (starts[i + 1] if i + 1 < len(starts) else a + 2) for i, a in enumerate(starts)}
            mel = [(a, max(0.5, min(d, nxt[a] - a)), x, v, m) for (a, d, x, v, m) in mel]
            bars = harmony(notes, span[0], max(span[1], span[0] + 4 * 4 * land["beat"]), land["shift"])
            bass, mid, top = arrangement(land, bars)
            name = music_name(n)
            lv = LEVELS.get(land["name"], [90, 90, 90])
            mm_music.write(out / f"{name}.mid", bpm, [
                ("MELODIE", [(a, d, x, v) for (a, d, x, v, m) in mel], None, [(a, m) for (a, d, x, v, m) in mel if m]),
                (land["sounds"][0], bass, lv[0]),
                (land["sounds"][1], mid, lv[1]),
                (land["sounds"][2], top, lv[2])])
            m = mm_music.level_music(out / f"{name}.mid")
            print(f"{n:2d} {name:11s} {bpm:3d} bpm  {kinds:6s}  " + "  ".join(
                f"{g['kind']}:{'/'.join('+'.join(str(k) for k in s) for s in g['play'])}" for g in m['gates']))


if __name__ == "__main__":
    build(sys.argv[1] if len(sys.argv) > 1 else ROOT / "music")
