#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# app.sh DIR: builds the game with Nugget's own SDK (DIR: see build.sh), adds
# the pictures, and puts it on an 800K floppy: build/Bit Rink, and
# build/bit-rink.dsk and .image (or build/Nugget Hockey and so on: see
# src/game.h).
# Needs Docker, and Python's machfs for the floppy.
set -e
D=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."
mkdir -p build
GAME=$(tools/game.sh GAME)
DISK=build/$(tools/game.sh GAME_FILE).dsk
docker run --rm -v "$D/x-tools:/home/build/x-tools:ro" -v "$D/work:/home/build/work:ro" \
  -v "$D/src/userland:/userland:ro" -v "$D/src/src/linux/arch/m68k/include:/src/linux/arch/m68k/include:ro" -v "$PWD:/game" -w /game/src \
  -e PATH=/home/build/x-tools/m68k-macplus-uclinux-uclibc/bin:/usr/bin:/bin debian:trixie \
  bash /userland/nugapp/build-app.sh /game/build/program main.c draw.c screens.c engine.c shootout.c fixed.c nugget.c plat_mac.c
python3 tools/nugget/add-art.py build/program "$(tools/game.sh ART_FILE)" "build/$GAME"
python3 "$D/src/sdk/mkdisk.py" "$DISK" --name "$GAME" --games "build/$GAME"
python3 tools/nugget/room.py "$D/src/sdk/mkdisk.py" "$DISK" "$GAME"
