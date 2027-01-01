#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# onedisk.sh DIR: puts the game (build/Bit Rink, from tools/nugget/app.sh) on a
# disk that starts straight into it: build/bit-rink-one-disk.dsk and .image.
# DIR has the system base.sh made. Needs genromfs, zopfli and Python's machfs.
set -e
D=$(cd "$1" && pwd)
cd "$(dirname "$0")/../.."
W=build/onedisk
GAME=$(tools/game.sh GAME)
DISK=build/$(tools/game.sh GAME_FILE)-one-disk.dsk
mkdir -p $W/root
cp -a "$D/root/." $W/root/
install -m 755 "build/$GAME" "$W/root/apps/$GAME"
genromfs -f $W/romfs.bin -d $W/root -V macplus
zopfli --gzip -c $W/romfs.bin > $W/romfs.gz
python3 -I - "$D" $W <<'PY'
import struct, sys
base, w = sys.argv[1:]
read = lambda name: open(name, 'rb').read()
size = int(read(base + '/kernel.size')) + len(read(w + '/romfs.bin'))
with open(w + '/stream.bin', 'wb') as f:
    f.write(read(base + '/kernel.gz') + read(w + '/romfs.gz') + struct.pack('>I', size))
PY
[ "$(stat -c %s $W/stream.bin)" -le 798000 ] || { echo "too big for one disk: $(stat -c %s $W/stream.bin) bytes"; exit 1; }
python3 "$D/mkfloppy.py" --header "$D/bootblock-header.bin" --boot "$D/boot.bin" --stage2 "$D/stage2.bin" \
  --stream "base,,$W/stream.bin" --volname "$GAME" --out "$DISK"
echo "one disk: $(stat -c %s $W/stream.bin) bytes of system and game"
