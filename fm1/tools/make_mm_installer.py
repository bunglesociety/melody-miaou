#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the installer as ONE file to open from the disk in Chrome (file://, nothing sent anywhere): its install
page (web/melody-miaou/install.html) with the package and the game's picture (a door that sings) inside.

  tools/make_mm_installer.py PACKAGE.fwsc OUT.html [VERSION]"""
import base64
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WEB = ROOT / "web"
sys.path.insert(0, str(ROOT / "tools"))
from make_m1_installer import product_of, strip_module  # noqa: E402


def main(pkg, out, version="0.1 beta"):
    raw = Path(pkg).read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_\d\d\d", product) or b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: not an FM-1 package (identity {product!r})")
    if product != "FM-1_895":
        print(f"warning: {pkg} is {product}, not Melody Miaou's FM-1_895")
    html = (WEB / "melody-miaou" / "install.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((WEB / f).read_text(encoding="utf-8")) for f in ("fm1pkg.js", "fm1ota.js"))
    hero = "data:image/gif;base64," + base64.b64encode((WEB / "melody-miaou" / "img" / "porte.gif").read_bytes()).decode()
    meta = {"version": version, "product": product, "local": 1, "b64": base64.b64encode(raw).decode()}
    for mark, val in (("/*LIB*/", lib), ("/*META*/", json.dumps(meta)), ("/*HERO*/", hero)):
        if html.count(mark) != 1:
            raise SystemExit(f"install.html must contain {mark} once")
        html = html.replace(mark, val)
    Path(out).write_text(html, encoding="utf-8")
    print(f"installer: {out} ({len(html)} B, {product}, {version})")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    main(*sys.argv[1:4])
