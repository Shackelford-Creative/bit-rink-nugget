# SPDX-License-Identifier: GPL-2.0-only
# pins.sh: which versions of other people's source the disks are built from.
# build.sh builds them and sources.sh packs them for a release. BusyBox and
# uClibc-ng are the versions Nugget's own scripts ask for.
NUGGET=0f9b1b412f5157dfa1afc3e47dc1fc86f25b4830
LINUX=4fa7985a3433f5815a558b7a099d6498aa5cef9b
WINDOWS=3b20527696f29ddd6726f291400895a034fbec0a
BUSYBOX=1.36.1
UCLIBC=1.0.54
HFSUTILS=hfsutils_3.2.6.orig.tar.gz
HFSUTILS_AT=http://archive.ubuntu.com/ubuntu/pool/main/h/hfsutils/$HFSUTILS
HFSUTILS_SUM=bc9d22d6d252b920ec9cdf18e00b7655a6189b3f34f42e58d5bb152957289840
