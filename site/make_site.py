#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
"""Melody Miaou: the GitHub Pages home (docs/index.html) from the bunglesociety.com block (site/block.html).
On GitHub Pages the images are the page's own (img/...).  site/make_site.py"""
from pathlib import Path
root = Path(__file__).resolve().parent.parent
import html, re
block = (root / "site" / "block.html").read_text(encoding="utf-8")

# the game's guide, the same words as the install page (fm1/web/melody-miaou/install.html)
src = (root / "fm1" / "web" / "melody-miaou" / "install.html").read_text(encoding="utf-8")
def strings(lang):
    a = src.index("  fr: {") if lang == "fr" else src.index("  en: {")
    b = src.index("  en: {") if lang == "fr" else len(src)
    blk = src[a:b]
    def get(k):
        m = re.search(r'\n    ' + k + r': "((?:[^"\\]|\\.)*)"', blk)
        return html.escape(m.group(1).replace('\\"', '"'), quote=False)
    return get
guide = []
for lang, title, intro in (("fr", "Mode d'emploi", "next1"), ("en", "How to play", "next1")):
    get = strings(lang)
    guide.append(f'<h2 class="px {lang}">{title}</h2>')
    first = ("Une fois installé, le FM-1 démarre sur l'écran titre de Melody Miaou : joue une note pour commencer."
             if lang == "fr" else "Once installed, the FM-1 starts on Melody Miaou's title screen: play a note to begin.")
    guide.append(f'<div class="card {lang}">\n<p style="margin-bottom:10px">{first}</p>\n<dl class="guide">')
    for i in range(1, 12):
        guide.append(f'  <dt>{get(f"c{i}t")}</dt><dd>{get(f"c{i}")}</dd>')
    guide.append('</dl>\n</div>')
block = re.sub(r"<!--GUIDE-->.*?<!--/GUIDE-->", "<!--GUIDE-->\n" + "\n".join(guide) + "\n<!--/GUIDE-->", block, flags=re.S)
(root / "site" / "block.html").write_text(block, encoding="utf-8")
block = block.replace("https://bunglesociety.github.io/melody-miaou/img/", "img/")
page = ('<!doctype html>\n<html lang="fr">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Melody Miaou</title>\n'
        '<style>html, body { margin: 0; }</style>\n</head>\n<body>\n' + block + '\n</body>\n</html>\n')
(root / "docs" / "index.html").write_text(page, encoding="utf-8")
print("docs/index.html", len(page))
