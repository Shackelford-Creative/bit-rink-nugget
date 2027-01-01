#!/bin/sh
# build.sh DIR: builds Nugget Linux from its source into DIR, as its README
# says to (its "set" with the desktop), and leaves what the tests need:
#   DIR/x-tools, DIR/work/sysroot-bb   the compiler and C library for apps
#   DIR/src                            Nugget's source, with its SDK
#   DIR/image.bin                      the kernel and desktop, for tools/plus
# Needs Docker, about 15 GB and about an hour; the versions are pinned here.
set -e
NUGGET=0f9b1b412f5157dfa1afc3e47dc1fc86f25b4830
LINUX=4fa7985a3433f5815a558b7a099d6498aa5cef9b
WINDOWS=3b20527696f29ddd6726f291400895a034fbec0a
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

docker build -q -t macplus-build "$S/docker"
mkdir -p "$D/x-tools" "$D/work" "$S/writer/build" "$S/floppy/build" "$D/out"
# (the container's user isn't this one)
chmod -R a+rwX "$D/x-tools" "$D/work" "$D/out" "$S/floppy" "$S/hfs"
docker run --rm -e NET=1 -e CROSS=m68k-macplus-uclinux-uclibc- \
  -v "$D/x-tools:/home/build/x-tools" -v "$D/work:/home/build/work" -v "$D/out:/image" \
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
