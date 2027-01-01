#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# sources.sh OUT.tar: packs the source of everything on both disks, for a
# release to carry (RELEASING.md): this repository as committed, and each of
# the others at the version build.sh builds. About 300 MB and a few minutes.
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
at mackerel-linux crmaykish/mackerel-linux $LINUX & a=$!
at microwindows ghaerr/microwindows $WINDOWS
get busybox-$BUSYBOX.tar.bz2 https://busybox.net/downloads/busybox-$BUSYBOX.tar.bz2
get uClibc-ng-$UCLIBC.tar.xz https://downloads.uclibc-ng.org/releases/$UCLIBC/uClibc-ng-$UCLIBC.tar.xz
get $HFSUTILS $HFSUTILS_AT
wait $a
# (Nugget's scripts have to be asking for the same versions)
tar xzf "$W/$N/nugget-linux.tar.gz" -C "$W"
grep -q "^VER=$UCLIBC\$" "$W"/nugget-linux-*/docker/build-uclibc.sh || { echo "sources.sh: another uClibc-ng now"; exit 1; }
grep -q "^BB_VER=$BUSYBOX\$" "$W"/nugget-linux-*/userland/build-userland.sh || { echo "sources.sh: another BusyBox now"; exit 1; }
cat > "$W/$N/SHA256SUMS" <<SUMS
b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314  busybox-$BUSYBOX.tar.bz2
d1ecf65cc2217dd4118a4dafc1abf27c585b5cb578f3bd7991fc640b79643ff2  uClibc-ng-$UCLIBC.tar.xz
$HFSUTILS_SUM  $HFSUTILS
SUMS
(cd "$W/$N" && sha256sum -c SHA256SUMS)
cat > "$W/$N/README.txt" <<TXT
The source of everything on the $(tools/game.sh GAME) floppies.

game.tar.gz                the game, with the scripts that build both disks
                           (commit $(git rev-parse HEAD))
nugget-linux.tar.gz        Nugget Linux: its desktop, app library and floppy
                           loader, its changes to the rest (patches/, desktop/,
                           userland/, hfs/), its settings and its build scripts
                           (github.com/ActionRetro/nugget-linux, $NUGGET)
mackerel-linux.tar.gz      the Linux kernel it starts from
                           (github.com/crmaykish/mackerel-linux, $LINUX)
busybox-$BUSYBOX.tar.bz2     the shell and small tools
uClibc-ng-$UCLIBC.tar.xz    the C library
microwindows.tar.gz        the desktop's icons and one of its fonts
                           (github.com/ghaerr/microwindows, $WINDOWS)
$HFSUTILS   the part of Nugget Linux that reads Macintosh disks

game/tools/nugget/build.sh shows how they go together, with the changes the
one-disk version makes in game/tools/onedisk. The plain floppy has only the
game, which contains Nugget Linux's app library and uClibc-ng.
Each has its own license inside.
TXT
tar cf "$OUT" -C "$W" "$N"
ls -l "$OUT"
