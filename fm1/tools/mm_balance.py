#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the levels of the music's layers, from the robot's recordings of each layer alone and of the tune
alone (MIXCHECK=1 build/host/mm_test DIR: DIR/mix_NN_L.wav, L 0..2 a layer, 4 the tune): each layer of a landscape
set about 2 dB under its tunes (its level's dB in the firmware's LEVEL_DB_X10, build/gen/felucca_tables.h), written
to music/album/levels.json for tools/mm_album.py.
    tools/mm_balance.py DIR"""
import json
import math
import re
import sys
import wave
from pathlib import Path

import mm_album

ROOT = Path(__file__).resolve().parent.parent
UNDER_DB = 2.0


def rms(p):
    w = wave.open(str(p))
    b = w.readframes(w.getnframes())
    n = len(b) // 2
    s = sum(v * v for v in memoryview(b).cast('h')) / max(1, n)
    return math.sqrt(s)


def main(d):
    d = Path(d)
    t = (ROOT / "build" / "gen" / "felucca_tables.h").read_text()
    db = [int(x) for x in re.search(r'LEVEL_DB_X10\[[^\]]*\]\s*=\s*\{([^}]*)\}', t).group(1).split(',') if x.strip()]
    old = json.loads(mm_album.LEVELS_FILE.read_text()) if mm_album.LEVELS_FILE.exists() else {}
    out = {}
    for land in mm_album.LANDS:
        lv = old.get(land["name"], [90, 90, 90])
        new = []
        for j in range(3):
            diffs = []
            for n in land["levels"]:
                tune, layer = rms(d / f"mix_{n:02d}_4.wav"), rms(d / f"mix_{n:02d}_{j}.wav")
                if layer > 1 and tune > 1:
                    diffs.append(20 * math.log10(tune / layer))
            have = sum(diffs) / len(diffs)
            want = db[lv[j]] / 10 + (have - UNDER_DB)
            new.append(min(range(128), key=lambda i: abs(db[i] / 10 - want)))
            print(f"{land['name']:9s} {land['sounds'][j]:26s} {have:5.1f} dB under the tune: {lv[j]} -> {new[-1]}")
        out[land["name"]] = new
    mm_album.LEVELS_FILE.write_text(json.dumps(out, indent=1))


if __name__ == "__main__":
    main(sys.argv[1])
