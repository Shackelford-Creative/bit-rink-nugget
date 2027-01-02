#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# sources.sh OUT.tar: packs the source of everything on the floppy, for a
# release to carry (RELEASING.md): this repository as committed, and what
# is built into the game, at the versions build.sh builds.
set -e
OUT=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
cd "$(dirname "$0")/../.."
. tools/nugget/pins.sh
N=$(tools/game.sh GAME_FILE)-$(sed -n 's/^#define VERSION[[:space:]]*"\(.*\)".*/\1/p' src/version.h)-sources
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir "$W/$N"
get() { curl -sSfL --retry 3 -o "$W/$N/$1" "$2"; }
at() { get "$1.tar.gz" "https://codeload.github.com/$2/tar.gz/$3"; }
git archive --format=tar.gz --prefix=game/ -o "$W/$N/game.tar.gz" HEAD
at nugget-linux ActionRetro/nugget-linux $NUGGET
get uClibc-ng-$UCLIBC.tar.xz https://downloads.uclibc-ng.org/releases/$UCLIBC/uClibc-ng-$UCLIBC.tar.xz
# (Nugget's scripts have to be asking for the same version)
tar xzf "$W/$N/nugget-linux.tar.gz" -C "$W"
grep -q "^VER=$UCLIBC\$" "$W"/nugget-linux-*/docker/build-uclibc.sh || { echo "sources.sh: another uClibc-ng now"; exit 1; }
cat > "$W/$N/SHA256SUMS" <<SUMS
d1ecf65cc2217dd4118a4dafc1abf27c585b5cb578f3bd7991fc640b79643ff2  uClibc-ng-$UCLIBC.tar.xz
SUMS
(cd "$W/$N" && sha256sum -c SHA256SUMS)
cat > "$W/$N/README.txt" <<TXT
The source of everything on the $(tools/game.sh GAME) floppy, and of the Lisa's version.

game.tar.gz                the game, with the scripts that build it and the floppy
                           (commit $(git rev-parse HEAD))
nugget-linux.tar.gz        Nugget Linux. Its app library, userland/nugapp, is
                           built into the game
                           (github.com/ActionRetro/nugget-linux, $NUGGET)
uClibc-ng-$UCLIBC.tar.xz    the C library, which is too

game/tools/nugget/build.sh and app.sh show how they go together. Each has its
own license inside.
TXT
tar cf "$OUT" -C "$W" "$N"
ls -l "$OUT"
