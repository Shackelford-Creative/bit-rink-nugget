#!/bin/sh
# run.sh: the rules' tests, on this computer. "run.sh balance [games]" also
# prints the table of scores to set beside Bit Rink's own (README.md).
set -e
cd "$(dirname "$0")/.."
mkdir -p build
CC="${CC:-cc} -std=gnu99 -O2 -Wall -Wextra -DTESTING"
$CC -o build/test tests/test.c src/engine.c src/fixed.c -lm
build/test
if [ "$1" = balance ]; then
  $CC -o build/balance tests/balance.c src/engine.c src/fixed.c -lm
  build/balance "${2:-1500}"
fi
