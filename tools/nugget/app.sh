#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# app.sh DIR: builds the game with Nugget's own SDK (DIR: see build.sh), for
# the Macintosh and for the Lisa (or build/Nugget Hockey and so on: see
# src/game.h).
#   build/Bit Rink, build/bit-rink.dsk and .image    the Mac's, with the
#                          pictures at its end, and on an 800K floppy
#   build/bit-rink-lisa.zip    the Lisa's two files, and tools/lisa/add.py
#                          to put them on its hard disk with
#   build/lisa/disk.image  Nugget's hard disk for the Lisa with them on, for
#                          the tests (if DIR has lisa.image)
# Needs Docker, and Python's machfs for the floppy.
set -e
D=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."
mkdir -p build
GAME=$(tools/game.sh GAME)
DISK=build/$(tools/game.sh GAME_FILE).dsk
build() {	# PROGRAM CFLAGS PLATFORM.c
  docker run --rm -v "$D/x-tools:/home/build/x-tools:ro" -v "$D/work:/home/build/work:ro" \
    -v "$D/src/userland:/userland:ro" -v "$D/src/src/linux/arch/m68k/include:/src/linux/arch/m68k/include:ro" -v "$PWD:/game" -w /game/src \
    -e CFLAGS="$2" -e PATH=/home/build/x-tools/m68k-macplus-uclinux-uclibc/bin:/usr/bin:/bin debian:trixie \
    bash /userland/nugapp/build-app.sh "/game/build/$1" main.c draw.c screens.c engine.c shootout.c fixed.c nugget.c "$3"
}
build program "" plat_mac.c
build program-lisa -DLISA plat_lisa.c
python3 tools/nugget/add-art.py build/program "$(tools/game.sh ART_FILE)" "build/$GAME"
python3 "$D/src/sdk/mkdisk.py" "$DISK" --name "$GAME" --games "build/$GAME"
python3 tools/nugget/room.py "$D/src/sdk/mkdisk.py" "$DISK" "$GAME"

# the Lisa's: a folder to unpack, with the game for its Games folder in Games
L=build/lisa/$(tools/game.sh GAME_FILE)-lisa
rm -rf build/lisa
mkdir -p "$L/Games"
cp build/program-lisa "$L/Games/$GAME"	# (the container's user made it, which needn't be this one)
chmod 755 "$L/Games/$GAME"
cp "$(tools/game.sh ART_LISA)" "$L/Games/$GAME Art"
cp tools/lisa/add.py "$L/"
sed "s/@GAME@/$GAME/g; s/@FILE@/$(tools/game.sh GAME_FILE)/g" tools/lisa/README.txt > "$L/README.txt"
[ ! -f NAME-AND-LOOK.md ] || [ ! -d art ] || cp NAME-AND-LOOK.md "$L/"
cp LICENSE "$L/LICENSE.txt"
(cd build/lisa && rm -f "../${L##*/}.zip" && python3 -m zipfile -c "../${L##*/}.zip" "${L##*/}")
ls -l "$L/Games" "$L.zip" 2>/dev/null || ls -l "build/${L##*/}.zip"
[ ! -f "$D/lisa.image" ] || python3 "$L/add.py" "$D/lisa.image" build/lisa/disk.image
