#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# game.sh WHAT: what the game is called (GAME, GAME_TITLE, GAME_FILE) or which
# pictures it has (ART_FILE). Bit Rink's with the art folder here, and without
# it Nugget Hockey's: see src/game.h.
cd "$(dirname "$0")/.." || exit 1
f=art/game.h
[ -f $f ] || f=src/game.h
sed -n "s/^#define $1[[:space:]]*\"\([^\"]*\)\".*/\1/p" $f
