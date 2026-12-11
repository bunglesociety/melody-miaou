#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Alexis Arakis (Bungle Society)
# Melody Miaou: the release package, exactly as published.
#   ./build.sh   -> fm1/build/release-2.8.2/melody-miaou-fm1-2.8.2.fwsc
# Needs what Felucca needs (see fm1/BUILDING.md): the JieLi toolchain ($JIELI_TOOLCHAIN) and the AC79 SDK ($AC79_SDK).
# The identity, FM-1_895, is the same for every release (given by The Firmware Hub).
set -e
cd "$(dirname "$0")"
VERSION=2.8.2
(cd fm1 && python3 tools/build.py --release "$VERSION" --board fm1m)
