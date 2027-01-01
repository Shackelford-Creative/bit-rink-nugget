#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# build.sh: builds snowplus, with Snow's source in build/snow (needs git and Rust)
set -e
cd "$(dirname "$0")/../.."
REV=3cea37239e8d73f5e6d8ce383183e69065f50c0d
S=build/snow
if [ ! -f $S/patched ]; then
  mkdir -p $S
  [ -d $S/.git ] || git init -q $S
  git -C $S fetch -q --depth 1 https://github.com/twvd/snow $REV
  git -C $S checkout -q FETCH_HEAD
  git -C $S apply ../../tools/snow/realistic.patch
  touch $S/patched
fi
cargo build --release --manifest-path tools/snow/Cargo.toml --target-dir build/snow-target
cp build/snow-target/release/snowplus build/snowplus
