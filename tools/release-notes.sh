#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# release-notes.sh: the text of a GitHub release: what's new, from the top of
# CHANGELOG.md, how to play, and the source note that RELEASING.md asks for.
cd "$(dirname "$0")/.." || exit 1
. tools/nugget/pins.sh
G=$(tools/game.sh GAME)
F=$(tools/game.sh GAME_FILE)
V=$(sed -n 's/^#define VERSION[[:space:]]*"\(.*\)".*/\1/p' src/version.h)
awk '/^## /{n++; next} n==1' CHANGELOG.md | sed '/./,$!d'
cat <<TXT

## To play

- **On Nugget Linux,** on a Macintosh Plus, SE or Classic with 4 MB, or in an emulator: put in the floppy
  \`$F.dsk\`, open its icon, then Games, then $G. To keep it, drag it to the Games folder on your hard disk.
- **With nothing else:** start the Mac from \`$F-one-disk.dsk\`. The game is up in about two minutes, without sound.

The \`.image\` files are the same disks in DiskCopy form. Take whichever your floppy tool or emulator likes.

## Source

The code is under the GNU General Public License, version 2. \`$F-$V-sources.tar\` has the source of everything on
both disks: the game, and Nugget Linux at [${NUGGET%"${NUGGET#????????}"}](https://github.com/ActionRetro/nugget-linux/tree/$NUGGET)
with the Linux kernel, BusyBox and uClibc-ng it is built with.
TXT
[ ! -d art ] || echo 'The name and the art have [their own terms](NAME-AND-LOOK.md): share them freely with the game unchanged.' |
  sed "s|(NAME-AND-LOOK.md)|(https://github.com/Shackelford-Creative/bit-rink-nugget/blob/v$V/NAME-AND-LOOK.md)|"
echo
echo 'This is made from Nugget Linux, by Action Retro, and is not an official part of it.'
