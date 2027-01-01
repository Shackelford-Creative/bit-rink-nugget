#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# run.sh SECONDS LEVEL [OUTDIR EVERY]: the game on a simulated 68000 (sim.c).
# Needs gcc-m68k-linux-gnu, and Musashi (github.com/kstenerud/Musashi), built
# with make, at $MUSASHI.
set -e
cd "$(dirname "$0")/../.."
M=${MUSASHI:-tools/sim/musashi}
mkdir -p build
cc -O2 -I"$M" -o build/sim tools/sim/sim.c "$M"/m68kcpu.o "$M"/m68kops.o "$M"/m68kdasm.o "$M"/softfloat/softfloat.o -lm
m68k-linux-gnu-gcc -m68000 ${OPT:--Os} -ffreestanding -fno-builtin -fno-pic -fomit-frame-pointer -nostdlib -static -Wall \
  -Wl,-Ttext=0x1000 -Wl,--build-id=none -o build/game.elf tools/sim/start.S \
  src/main.c src/draw.c src/screens.c src/engine.c src/shootout.c src/fixed.c tools/sim/plat_sim.c
m68k-linux-gnu-objcopy -O binary build/game.elf build/game.bin
[ -n "$3" ] && mkdir -p "$3"
exec build/sim build/game.bin "$@"
