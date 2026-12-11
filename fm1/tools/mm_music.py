#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the music of a level, from a standard MIDI file (music/NAME.mid), for tools/gen_mm.py.

The file (format 0 or 1, any resolution; its first tempo is the level's; bars of 4 beats):
  the track named MELODIE   the tune, F3..G5 (MIDI 53..79: the FM-1's keys), one note at a time (2 or 3 together in an
                            ACCORD phrase). Its phrases are parted by a rest of a quarter note or more; the gates take
                            them in order, the phrases left over are played only at the star, where the whole tune plays
                            with everything (in eighth notes up to 8 bars, else in quarters up to 16). A phrase: 2 to 8
                            steps.
                            A marker (text) on a phrase's first note says its gate:
                              (none)    repeat: the bird sings it, the keys lit; play it back
                              FIN       finish the phrase: the bird stops before its last note: find it (that note)
                              OREILLE   by ear: the bird sings it, no light
                              ACCORD    chords: its steps 2 or 3 keys together, lit together; play them together
                              QUESTION  this phrase and the next: the bird sings both, the child plays the answer
                              COULEUR   this phrase and the next (the same tune in another colour): the bird sings
                                        both; the child plays the second
  three more tracks         the arrangement, in the order it comes in: the first from the start of the level, the second
                            once the first gate is open, the third once the second is (and all of it at the star). Each
                            loops (16th notes, 4 bars at most: its length rounded up to whole bars); up to 4 notes
                            together (a chord: its notes start together and last as long as the longest).
                            The track's name says its sound: "NAME : ENGINE PRESET" (PHYS HARP, VILLE SOUFFLE, FM6 BELL,
                            ...; the engines and their presets: the firmware's tables). A control change 7 sets its
                            level (0..127; default 90).
  The sound of the tune and of the keys is the one chosen on PRESETS (the piano first).
"""
import re
import struct
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "firmware" / "src"
ENGINES = {"ANALOG": (0, None), "PHASE": (2, "eng_phase.c"), "SAMPLE": (4, None), "VOICE": (5, "eng_formant.c"),
           "GRAIN": (8, "eng_grain.c"), "PHYS": (9, "eng_phys.c"), "DRUM": (10, "eng_drum.c"), "FM6": (12, "eng_fm6.c"),
           "VILLE": (13, "eng_ville.c"), "LOFI": (3, "../engines/src/eng_lofi.c")}


def presets(engine):
    e, f = ENGINES[engine]
    if not f:
        return ["PIANO"] if engine == "SAMPLE" else []
    s = (SRC / f).read_text()
    m = re.search(r"_PRESETS\[\] = \{(.*?)\n\};", s, re.S)
    return re.findall(r'\{"([A-Z0-9 .\-]+)"', m.group(1))


def sound(name):
    """'HARPE : PHYS HARP' -> (engine number, preset index)"""
    if ':' not in name:
        raise SystemExit(f"music: track {name!r}: its name must say its sound, 'NAME : ENGINE PRESET'")
    spec = name.split(':', 1)[1].strip().upper()
    eng, _, pre = spec.partition(' ')
    if eng not in ENGINES:
        raise SystemExit(f"music: track {name!r}: engine {eng} (one of {', '.join(ENGINES)})")
    names = presets(eng)
    if pre.strip() not in names:
        raise SystemExit(f"music: track {name!r}: {eng} has no preset {pre!r} ({', '.join(names)})")
    return ENGINES[eng][0], names.index(pre.strip())


# ------------------------------------------------------------------ reading
def _vlq(b, i):
    v = 0
    while True:
        c = b[i]; i += 1
        v = (v << 7) | (c & 127)
        if not c & 128:
            return v, i


def read(path):
    b = Path(path).read_bytes()
    if b[:4] != b"MThd":
        raise SystemExit(f"{path}: not a MIDI file")
    fmt, ntrk, div = struct.unpack(">HHH", b[8:14])
    if div & 0x8000:
        raise SystemExit(f"{path}: SMPTE time is not supported")
    i, tracks, tempo = 14, [], None
    for _ in range(ntrk):
        if b[i:i + 4] != b"MTrk":
            raise SystemExit(f"{path}: broken track")
        n = struct.unpack(">I", b[i + 4:i + 8])[0]
        j, end, t, run = i + 8, i + 8 + n, 0, 0
        tr = {"name": "", "notes": [], "level": None, "marks": []}
        on = {}
        while j < end:
            dt, j = _vlq(b, j)
            t += dt
            st = b[j]
            if st == 0xFF:
                typ = b[j + 1]
                ln, j = _vlq(b, j + 2)
                data = b[j:j + ln]; j += ln
                if typ == 0x03 and not tr["name"]:
                    tr["name"] = data.decode("latin-1").strip()
                if typ in (0x01, 0x06):
                    tr["marks"].append((t, data.decode("latin-1").strip().upper()))
                if typ == 0x51 and tempo is None:
                    tempo = int.from_bytes(data, "big")
                continue
            if st in (0xF0, 0xF7):
                ln, j = _vlq(b, j + 1)
                j += ln
                continue
            if st & 0x80:
                run = st; j += 1
            st = run
            hi = st & 0xF0
            if hi in (0xC0, 0xD0):
                d = (b[j],); j += 1
            else:
                d = (b[j], b[j + 1]); j += 2
            if hi == 0x90 and d[1]:
                on.setdefault(d[0], []).append((t, d[1]))
            elif hi == 0x80 or (hi == 0x90 and not d[1]):
                if on.get(d[0]):
                    t0, v = on[d[0]].pop(0)
                    tr["notes"].append((t0, t, d[0], v))
            elif hi == 0xB0 and d[0] == 7 and tr["level"] is None:
                tr["level"] = d[1]
        tr["notes"].sort()
        tr["end"] = t
        tracks.append(tr)
        i = end
    bpm = round(60_000_000 / tempo) if tempo else 120
    marks = [m for t in tracks for m in t["marks"]]
    out = [t for t in tracks if t["notes"]]
    for t in out:
        if t["name"].upper().startswith("MELODIE"):
            t["marks"] = marks
    return div, bpm, out


def level_music(path):
    """-> dict(bpm, gates [dict(kind, sing [[keys] a step; [] a pause], play [[keys]])], tune [(step, len, [keys])], tdiv
       (its steps: 1 eighths, 0 quarters), tlen (steps), parts [(eng, preset, level, nstep16, [(step16, len16, [notes], vel)])]); the gates: every phrase read as one
       (gen_mm.py takes as many as the town has, the others are the star's)"""
    ppq, bpm, tracks = read(path)
    if not 40 <= bpm <= 240:
        raise SystemExit(f"{path}: tempo {bpm}")
    mel = [t for t in tracks if t["name"].upper().startswith("MELODIE")]
    arr = [t for t in tracks if not t["name"].upper().startswith("MELODIE")]
    if len(mel) != 1 or len(arr) != 3:
        raise SystemExit(f"{path}: needs one track MELODIE and three more (has {[t['name'] for t in tracks]})")
    e8, e16 = ppq // 2, ppq // 4
    steps = []                                                    # [(t0, t1, [keys])]: notes starting together
    for (t0, t1, n, v) in mel[0]["notes"]:
        if not 53 <= n <= 79:
            raise SystemExit(f"{path}: MELODIE note {n} off the FM-1's keys (53..79)")
        if steps and abs(t0 - steps[-1][0]) <= e16 // 4:
            steps[-1][2].append(n - 53)
            steps[-1][1] = max(steps[-1][1], t1)
        else:
            if steps and t0 < steps[-1][1] - e16 // 4:
                raise SystemExit(f"{path}: MELODIE: a note starts while another sounds (tick {t0})")
            steps.append([t0, t1, [n - 53]])
    phrases = []                                                  # [(kind mark, [steps])]
    for k, st in enumerate(steps):
        if k == 0 or st[0] - steps[k - 1][1] >= ppq - e16 // 4:
            mk = next((m for (mt, m) in mel[0]["marks"] if abs(mt - st[0]) <= e16), "")
            phrases.append([mk, []])
        phrases[-1][1].append(st)
    for mk, p in phrases:
        if not (2 if mk else 1) <= len(p) <= 8:                   # (a repeat may be one note: the very first gate)
            raise SystemExit(f"{path}: a phrase of {len(p)} steps: 1 (a repeat) or 2 to 8")
        if mk != "ACCORD" and any(len(s[2]) > 1 for s in p):
            raise SystemExit(f"{path}: notes together outside an ACCORD phrase (tick {p[0][0]})")
        if mk == "ACCORD" and any(len(s[2]) > 3 for s in p):
            raise SystemExit(f"{path}: an ACCORD step of more than 3 notes")
    gates, i = [], 0
    KIND = {"": "R", "FIN": "F", "OREILLE": "O", "ACCORD": "A", "QUESTION": "Q", "COULEUR": "C"}
    while i < len(phrases):
        mk, p = phrases[i]
        if mk not in KIND:
            raise SystemExit(f"{path}: marker {mk!r} (FIN OREILLE ACCORD QUESTION COULEUR)")
        kind = KIND[mk]
        ks = [s[2] for s in p]
        if kind in "QC":
            if i + 1 >= len(phrases):
                raise SystemExit(f"{path}: {mk} needs the phrase after it")
            if len(ks) + 1 + len(phrases[i + 1][1]) > 16:
                raise SystemExit(f"{path}: {mk}: the bird sings 16 steps at most")
            ks2 = [s[2] for s in phrases[i + 1][1]]
            sing = ks + [[]] + ks2
            gates.append(dict(kind=kind, sing=sing, play=ks2))
            i += 2
            continue
        gates.append(dict(kind=kind, sing=ks[:-1] if kind == "F" else ks, play=ks[-1:] if kind == "F" else ks))
        i += 1
    for grid in (e8, ppq):                                         # in eighths (8 bars), else in quarters (16 bars)
        tune = []
        for (t0, t1, ks) in steps:
            s = round(t0 / grid)
            tune.append((s, max(1, round(t1 / grid) - s), ks))
        nstep = (tune[-1][0] + tune[-1][1] + 7) // 8 * 8
        if nstep <= 64:
            break
    else:
        raise SystemExit(f"{path}: MELODIE over 16 bars")
    parts = []
    for tr in arr:
        eng, pre = sound(tr["name"])
        groups = {}
        for (t0, t1, n, v) in tr["notes"]:
            s = round(t0 / e16)
            g = groups.setdefault(s, [0, [], 0])
            g[0] = max(g[0], round(t1 / e16) - s)
            g[1].append(n)
            g[2] = max(g[2], v)
        ev = []
        for s in sorted(groups):
            ln, ns, v = groups[s]
            if len(ns) > 4:
                raise SystemExit(f"{path}: {tr['name']}: {len(ns)} notes together at 16th {s} (4 at most)")
            ev.append([s, max(1, ln), sorted(ns), v])
        n16 = max(round(tr["end"] / e16), ev[-1][0] + ev[-1][1])
        n16 = (n16 + 15) // 16 * 16
        if n16 > 64:
            raise SystemExit(f"{path}: {tr['name']}: over 4 bars")
        for k in range(len(ev) - 1):                                # (a note held into the next: cut there)
            ev[k][1] = min(ev[k][1], ev[k + 1][0] - ev[k][0])
        ev[-1][1] = min(ev[-1][1], n16 - ev[-1][0])
        parts.append((eng, pre, tr["level"] if tr["level"] is not None else 90, n16, [tuple(e) for e in ev]))
    return dict(bpm=bpm, gates=gates, tune=tune, tdiv=1 if grid == e8 else 0, tlen=nstep, parts=parts)



# ------------------------------------------------------------------ writing (the sketches: tools/mm_compose.py)
def _v(n):
    out = [n & 127]
    n >>= 7
    while n:
        out.insert(0, (n & 127) | 128)
        n >>= 7
    return bytes(out)


def write(path, bpm, tracks, ppq=480):
    """tracks: [(name, [(start_beats, len_beats, note, vel)], level or None[, [(beats, marker text)]])]"""
    chunks = []
    for k, tr in enumerate(tracks):
        name, notes, level = tr[:3]
        marks = tr[3] if len(tr) > 3 else []
        ev = [(0, b"\xFF\x03" + _v(len(name.encode("latin-1"))) + name.encode("latin-1"))]
        if k == 0:
            ev.append((0, b"\xFF\x51\x03" + (60_000_000 // bpm).to_bytes(3, "big")))
            ev.append((0, b"\xFF\x58\x04\x04\x02\x18\x08"))
        if level is not None:
            ev.append((0, bytes([0xB0 | k, 7, level])))
        for (s, m) in marks:
            b = m.encode("latin-1")
            ev.append((round(s * ppq), b"\xFF\x06" + _v(len(b)) + b))
        for (s, ln, n, v) in notes:
            ev.append((round(s * ppq), bytes([0x90 | k, n, v])))
            ev.append((round((s + ln) * ppq) - 1, bytes([0x80 | k, n, 0])))
        ev.sort(key=lambda e: (e[0], e[1][0] & 0xF0 == 0x90))
        data, t = b"", 0
        for (tt, m) in ev:
            data += _v(tt - t) + m
            t = tt
        data += _v(0) + b"\xFF\x2F\x00"
        chunks.append(b"MTrk" + struct.pack(">I", len(data)) + data)
    Path(path).write_bytes(b"MThd" + struct.pack(">IHHH", 6, 1, len(chunks), ppq) + b"".join(chunks))
