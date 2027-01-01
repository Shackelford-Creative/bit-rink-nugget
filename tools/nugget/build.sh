#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-only
# build.sh DIR: builds Nugget Linux from its source into DIR, as its README
# says to (its "set" with the desktop), and leaves what the tests need:
#   DIR/x-tools, DIR/work/sysroot-bb   the compiler and C library for apps
#   DIR/src                            Nugget's source, with its SDK
#   DIR/image.bin                      the kernel and desktop, for tools/plus
#   DIR/onedisk                        the one-disk version's system (tools/onedisk)
# Needs Docker, about 15 GB and about an hour; the versions are pinned here.
set -e
NUGGET=0f9b1b412f5157dfa1afc3e47dc1fc86f25b4830
LINUX=4fa7985a3433f5815a558b7a099d6498aa5cef9b
WINDOWS=3b20527696f29ddd6726f291400895a034fbec0a
HERE=$(cd "$(dirname "$0")/../onedisk" && pwd)
LOGO=$HERE/../../art/logo.txt
[ -f "$LOGO" ] || LOGO=$HERE/logo.txt
mkdir -p "$1"
D=$(cd "$1" && pwd)
S=$D/src

at() {	# REPOSITORY COMMIT DIR: that commit alone, without its history
  [ -d "$3/.git" ] || git init -q "$3"
  git -C "$3" fetch -q --depth 1 "https://github.com/$1" "$2"
  git -C "$3" checkout -q FETCH_HEAD
}
if [ ! -f "$D/sources" ]; then
  at ActionRetro/nugget-linux $NUGGET "$S"
  at crmaykish/mackerel-linux $LINUX "$S/src/linux"
  git -C "$S/src/linux" apply "$S/patches/linux-7.3.5-macplus.patch"
  at ghaerr/microwindows $WINDOWS "$S/desktop/microwindows"
  git -C "$S/desktop/microwindows" apply "$S/desktop/microwindows.patch"
  H=hfsutils_3.2.6.orig.tar.gz
  curl -sfL --retry 3 -o "$D/$H" "http://archive.ubuntu.com/ubuntu/pool/main/h/hfsutils/$H"
  echo "bc9d22d6d252b920ec9cdf18e00b7655a6189b3f34f42e58d5bb152957289840  $D/$H" | sha256sum -c -
  tar xf "$D/$H" -C "$S/hfs"
  patch -s -p1 -d "$S/hfs/hfsutils-3.2.6" < "$S/hfs/hfsutils.patch"
  python3 -I "$S/mklogo.py" "$S/asciilogo.txt" > "$S/src/linux/arch/m68k/68000/macplus/nugget_logo.h"
  touch "$D/sources"
fi

# GMP from GNU itself: the address the toolchain's builder tries first has given
# GitHub's machines something else (which its checksum turned away)
G=gmp-6.3.0.tar.xz
mkdir -p "$D/tarballs"
[ -f "$D/tarballs/$G" ] || curl -sfL --retry 5 --retry-all-errors -o "$D/tarballs/$G" "https://ftp.gnu.org/gnu/gmp/$G"
echo "e85a0dab5195889948a3462189f0e0598d331d3457612e2d3350799dba2e244316d256f8161df5219538eb003e4b5343f989aaa00f96321559063ed8c8f29fd2  $D/tarballs/$G" | sha512sum -c -

docker build -q -t macplus-build "$S/docker"
mkdir -p "$D/x-tools" "$D/work" "$S/writer/build" "$S/floppy/build" "$D/out"
# (the container's user isn't this one)
chmod -R a+rwX "$D/tarballs" "$D/x-tools" "$D/work" "$D/out" "$S/floppy" "$S/hfs"
docker run --rm -e NET=1 -e CROSS=m68k-macplus-uclinux-uclibc- \
  -v "$D/tarballs:/home/build/src" -v "$D/x-tools:/home/build/x-tools" -v "$D/work:/home/build/work" -v "$D/out:/image" \
  -v "$S/src:/src" -v "$S:/out" -v "$S/docker:/scripts" -v "$S/floppy:/floppy" -v "$S/userland:/userland" \
  -v "$S/desktop:/desktop" -v "$S/hfs:/hfs" -v "$S/doom:/doom" macplus-build bash -c '
    set -e
    ls /home/build/x-tools/*/bin/*-gcc >/dev/null 2>&1 || /scripts/build-toolchain.sh
    /scripts/build-uclibc.sh
    /userland/build-userland.sh 2>&1 | tail -20
    /scripts/kbuild.sh > /tmp/kernel.log 2>&1 || { tail -40 /tmp/kernel.log; exit 1; }
    /scripts/mkimage.sh /home/build/work/rootfs-desktop /image/image.bin
    # (what is in it, which is ours here; the directory itself is not)
    chmod -R a+rX /home/build/x-tools/* /home/build/work/sysroot-bb'
cp "$D/out/image.bin" "$D/image.bin"

# the one-disk version's: Nugget's single-disk system first, then ours from it
chmod a+rwX "$S/src/linux/arch/m68k/68000/macplus" "$S/src/linux/arch/m68k/68000/macplus/nugget_logo.h"
docker run --rm -e CROSS=m68k-macplus-uclinux-uclibc- -e HERE=/onedisk -v "$HERE:/onedisk:ro" \
  -e GAME="$(sh "$HERE/../game.sh" GAME)" -e GAME_TITLE="$(sh "$HERE/../game.sh" GAME_TITLE)" -e LOGO=/logo.txt -v "$LOGO:/logo.txt:ro" \
  -v "$D/x-tools:/home/build/x-tools" -v "$D/work:/home/build/work" \
  -v "$S/src:/src" -v "$S:/out" -v "$S/docker:/scripts" -v "$S/floppy:/floppy" -v "$S/userland:/userland" \
  -v "$S/desktop:/desktop" -v "$S/hfs:/hfs" -v "$S/doom:/doom" macplus-build bash -c '
    set -e
    /userland/build-userland.sh 2>&1 | tail -20
    /scripts/kbuild.sh > /tmp/kernel.log 2>&1 || { tail -40 /tmp/kernel.log; exit 1; }
    bash /onedisk/base.sh
    chmod -R a+rX /home/build/work/onedisk'
mkdir -p "$D/onedisk"
(cd "$D/work/onedisk" && cp -a kernel.gz kernel.size boot.bin stage2.bin bootblock-header.bin mkfloppy.py root "$D/onedisk/")
