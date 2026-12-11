#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the GitHub Pages home (docs/index.html) from the bunglesociety.com block (site/block.html).
On GitHub Pages the images are the page's own (img/...).  site/make_site.py"""
from pathlib import Path
root = Path(__file__).resolve().parent.parent
block = (root / "site" / "block.html").read_text(encoding="utf-8")
block = block.replace("https://bunglesociety.github.io/melody-miaou/img/", "img/")
page = ('<!doctype html>\n<html lang="fr">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Melody Miaou</title>\n'
        '<style>html, body { margin: 0; }</style>\n</head>\n<body>\n' + block + '\n</body>\n</html>\n')
(root / "docs" / "index.html").write_text(page, encoding="utf-8")
print("docs/index.html", len(page))
