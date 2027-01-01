#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# run.sh: the unit tests, on this computer: the rules, the drawing, the menu
# and game loop, and the Macintosh part. "run.sh balance [games]" also prints
# the table of scores to set beside Bit Rink's own (README.md).
cd "$(dirname "$0")/.." || exit 1
mkdir -p build
CC="${CC:-cc} -std=gnu99 -O2 -g -Wall -Wextra -DTESTING $SANITIZE"
RULES="src/engine.c src/shootout.c src/fixed.c"
bad=0
tests/version.sh || bad=1
t() {	# name, sources and options
  n=$1; shift
  $CC -o "build/$n" "tests/$n.c" "$@" -lm && "build/$n" || bad=1
}
t test $RULES
t test_draw $RULES src/draw.c src/screens.c
t test_draw -DSMALL $RULES src/draw.c src/screens.c	# (the Lisa's)
t test_draw -DSTAND_IN $RULES src/draw.c src/screens.c	# (Nugget Hockey's: src/game.h)
t test_main $RULES src/draw.c src/screens.c
t test_mac -Itests/fake -Isrc
if [ "$1" = balance ]; then
  t balance $RULES >/dev/null 2>&1; build/balance "${2:-1500}"
fi
exit $bad
