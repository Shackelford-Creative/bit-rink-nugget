#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# run.sh: the unit tests, on this computer: the rules, the drawing, the menu
# and game loop, and the Macintosh's and the Lisa's parts. "run.sh narrow" also looks for
# numbers that don't fit; "run.sh balance [games]" also prints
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
t test_draw_lisa -DLISA $RULES src/draw.c src/screens.c
t test_draw_lisa -DLISA -DSTAND_IN $RULES src/draw.c src/screens.c
t test_draw -DSTAND_IN $RULES src/draw.c src/screens.c	# (Nugget Hockey's: src/game.h)
t test_main $RULES src/draw.c src/screens.c
t test_mac -Itests/fake -Isrc
t test_main_lisa -DLISA $RULES src/draw.c src/screens.c
t test_lisa -DLISA -Itests/fake -Isrc
python3 tests/test_add.py || bad=1
if [ "$1" = narrow ]; then	# (needs clang) the rules again, stopping if a number's cut short: one that
  # doesn't fit its 16 bits comes out as another place on the ice
  clang -std=gnu99 -O1 -g -DTESTING -fsanitize=undefined,implicit-integer-truncation -fno-sanitize=shift \
    -fno-sanitize-recover=all -o build/narrow tests/test.c $RULES -lm && build/narrow || bad=1
fi
if [ "$1" = balance ]; then
  t balance $RULES >/dev/null 2>&1; build/balance "${2:-1500}"
fi
exit $bad
