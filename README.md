# Melody Miaou

[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

![The title](docs/img/title.png) ![A bird to play back](docs/img/bird.png) ![A boss](docs/img/boss.png) ![The studio](docs/img/studio.png)

**EN** · A game for the **M-VAVE FM-1**, imagined by Théo and his dad
([Bungle Society](https://www.youtube.com/@bunglesociety)). An island of melodies seen from above, screen by screen,
in four retro greens. Birds close the ways: they sing, the keys light up, you play it back and they fly off. Six
regions, six musical bosses to beat in a dance battle, six chord styles to learn, hidden scores, and a real 4-track
sequencer, the studio, to make your own music for the game. Everything plays on an 8-bit chip sound.

**FR** · Un jeu pour le **M-VAVE FM-1**, imaginé par Théo et son papa
([Bungle Society](https://www.youtube.com/@bunglesociety)). Une île des mélodies vue de dessus, écran par écran, en
quatre verts rétro. Des oiseaux ferment les passages : ils chantent, les touches s'allument, tu rejoues et ils
s'envolent. Six régions, six boss musicaux à battre en battle de danse, six styles en accords à apprendre, des
partitions cachées, et un vrai séquenceur 4 pistes, le studio, pour faire ta propre musique du jeu. Tout joue sur un son
de puce 8 bits.

> **Tested on older FM-1 units only / Testé sur les anciens FM-1 seulement.** On new-chip units (the M-VAVE logo
> printed on the front) it may work but is untested: at your own risk. / Sur les FM-1 à nouvelle puce (logo M-VAVE
> imprimé sur la face avant), il pourrait fonctionner mais n'a pas été testé : à tes risques.

## Install / Installer

In Chrome or Edge, on a computer / Dans Chrome ou Edge, sur un ordinateur :
[bunglesociety.github.io/melody-miaou/install/](https://bunglesociety.github.io/melody-miaou/install/)

The page holds the whole guide to the game and the studio, in French and English. / La page contient tout le mode
d'emploi du jeu et du studio, en français et en anglais.

The package is also on the [Releases](https://github.com/bunglesociety/melody-miaou/releases) page and in
`docs/firmware/`. Identity / identité : `FM-1_895`, the same for every release.

| File | SHA-256 |
|---|---|
| `melody-miaou-fm1-2.8.4.fwsc` | `14b615b4510c86f4c11afb23590449a40a93d1041af9ee1430b882279168193f` |

Installing replaces the M-VAVE firmware; its presets are lost. To go back: M-VAVE's updater with the official firmware
(its settings may need setting again, as with the other Felucca-based firmwares). Unofficial beta, no warranty: you
install it at your own risk. / L'installation remplace le firmware M-VAVE ; ses presets sont perdus. Pour revenir :
l'outil de mise à jour de M-VAVE avec le firmware officiel (ses réglages peuvent être à refaire, comme avec les autres
firmwares basés sur Felucca). Bêta non officielle, sans garantie : tu l'installes à tes risques.

## The controls / Les commandes

| | |
|---|---|
| K1 · K2 (SELECT · ALGORITHM) | the cat walks: left / right, up / down |
| Keys | the birds' melodies, the styles' chords |
| PLAY | the bird sings again |
| K4 | hear a style you have learnt (its chord lights up) |
| SEQ | the book: MY STYLES |
| PRESETS | the sound: SQUARE, THIN, FLUTE |
| SAVE | keeps the game now (it also keeps itself) |
| HOME held | the title: CONTINUE, NEW, STUDIO; ENV: options (difficulty EASY / NORMAL / HARD, levels, language, erase all) |

## Build / Compiler

`./build.sh` makes the package, byte for byte the released one (SHA-256 above). It needs what Felucca needs: the JieLi
toolchain and the AC79 SDK (see `fm1/BUILDING.md`). The game is the `fm1m` board of this tree:

- `fm1/firmware/src/mm_game.c`, `mm_draw.c`: the game and the studio
- `fm1/tools/gen_mm.py`, `mm_isle.py`, `mm_parts.py`, `mm_theme.py`: the island, the pictures, the scores, the theme
- `fm1/tests/mm_test.c`: a robot that plays the whole game on the computer
- `fm1/tools/make_mm_installer.py`: the install page (`fm1/web/melody-miaou/install.html`)

`fm1/` is Modular Compagnon's FM-1 tree (Felucca 0.9.3); it still builds the other boards too.

## Licences

The code is free software, **GPL-3.0-only** ([LICENSE](LICENSE)); the parts from others keep their licences
(`fm1/LICENSING.md`, `fm1/CREDITS.md`). **The music is not under the GPL**: the title theme and the game's songs are
his dad's compositions. See [MUSIC.md](MUSIC.md). All the pictures were drawn for this game, pixel by pixel in its source (`fm1/tools/gen_mm.py`, `fm1/tools/mm_isle.py`); the pixel letters are the [Silkscreen](https://github.com/googlefonts/silkscreen) font by Jason Kottke (SIL OFL 1.1).

Based on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (@kurogedelic),
[Hügelton Instruments](https://hugelton.com). Heartfelt thanks to him. M-VAVE and FM-1 are trademarks of their
respective owners; Melody Miaou is not made or supported by M-VAVE or Hügelton Instruments.
