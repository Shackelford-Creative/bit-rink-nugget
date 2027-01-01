#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# version.sh: the version is a SemVer one, and the changelog's newest is the same
cd "$(dirname "$0")/.." || exit 1
v=$(sed -n 's/^#define VERSION "\(.*\)"$/\1/p' src/version.h)
n='\(0\|[1-9][0-9]*\)'
echo "$v" | grep -qx "$n\.$n\.$n\(-[0-9A-Za-z][0-9A-Za-z.-]*\)\?" ||
  { echo "version: \"$v\" in src/version.h isn't a SemVer version"; exit 1; }
c=$(sed -n 's/^## \([^ ]*\).*/\1/p' CHANGELOG.md | head -1)
[ "$v" = "$c" ] || { echo "version: src/version.h has $v, CHANGELOG.md's newest is $c"; exit 1; }
echo "version: $v, 0 failed"
