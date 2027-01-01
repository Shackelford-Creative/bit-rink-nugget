#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# build.sh: makes build/plus, the Macintosh Plus stand-in (plus.c). Needs
# Musashi (github.com/kstenerud/Musashi), built with make, at $MUSASHI.
set -e
cd "$(dirname "$0")/../.."
M=${MUSASHI:-tools/plus/musashi}
mkdir -p build
cc -O2 -Wall -Wextra -I"$M" -o build/plus tools/plus/plus.c "$M"/m68kcpu.o "$M"/m68kops.o "$M"/m68kdasm.o "$M"/softfloat/softfloat.o -lm
