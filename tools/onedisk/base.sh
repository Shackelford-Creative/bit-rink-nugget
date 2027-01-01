#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# base.sh: in Nugget's build container (or with its folders in the same
# places), after its single-disk system is built (userland/build-userland.sh
# and docker/kbuild.sh without NET): makes the one-disk game's system from
# it in ~/work/onedisk, all but the game. HERE: this folder.
# GAME, GAME_TITLE, LOGO: its name, and the file with its logo (build.sh).
#   kernel.gz, kernel.size    the kernel, its own logo at the top of the messages
#   root/                     the root, with a smaller BusyBox and the desktop
#   boot.bin, stage2.bin      the loader, under its own name
set -e
W=/home/build/work
U=/userland
O=$W/onedisk
P=m68k-macplus-uclinux-uclibc-
FLTHDR=$(ls /home/build/x-tools/*/bin/*flthdr | head -1)
KLOGO=/src/linux/arch/m68k/68000/macplus/nugget_logo.h
mkdir -p $O/made

echo "one disk: the kernel"
[ -d $W/kbuild-onedisk ] || cp -a $W/kbuild $W/kbuild-onedisk
cp $KLOGO $O/made/nugget_logo.h
trap 'cp $O/made/nugget_logo.h $KLOGO' EXIT
python3 -I /out/mklogo.py $LOGO > $KLOGO
make -C /src/linux O=$W/kbuild-onedisk ARCH=m68k CROSS_COMPILE=$P -j$(nproc) > $O/made/kernel.log 2>&1 || { tail -30 $O/made/kernel.log; exit 1; }
cp $O/made/nugget_logo.h $KLOGO
V=$W/kbuild-onedisk/vmlinux
bss=0x$(${P}nm $V | awk '/ __bss_start$/{print $1}')
${P}objcopy -O binary --pad-to=$bss $V $O/made/kernel.bin
stat -c %s $O/made/kernel.bin > $O/kernel.size
zopfli -c $O/made/kernel.bin > $O/kernel.gz

echo "one disk: BusyBox"
[ -d $O/made/busybox ] || cp -a $W/busybox/busybox-1.36.1 $O/made/busybox
cd $O/made/busybox
/src/linux/scripts/kconfig/merge_config.sh -m -Q -O . $U/busybox-nommu-base.config $U/macplus.frag $U/macplus-single.frag $HERE/busybox.frag > /dev/null
(yes "" || true) | make ARCH=m68k CROSS_COMPILE=$P oldconfig > /dev/null
make ARCH=m68k CROSS_COMPILE=$P -j$(nproc) busybox_unstripped busybox.links > $O/made/busybox.log 2>&1 || { tail -30 $O/made/busybox.log; exit 1; }
$FLTHDR -s 10240 busybox_unstripped > /dev/null

echo "one disk: the desktop"
python3 -I $HERE/desktop.py $U/nugdesk.c $O/made/nugdesk.c
$U/nugdesk-fonts.sh /tmp
${P}gcc --sysroot=$W/sysroot-bb -DMACPLUS -DSINGLE -I$U -I/tmp -I/desktop -I/src/linux/arch/m68k/include \
  -Os -m68000 -msep-data -fno-common -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,-elf2flt \
  -Wl,-move-rodata -Wl,-u,__mulsi3,-u,__divsi3,-u,__udivsi3,-u,__modsi3,-u,__umodsi3 -o $O/made/nugdesk \
  $O/made/nugdesk.c $U/str68000.S $U/draw68000.S
$FLTHDR -s 8192 $O/made/nugdesk > /dev/null

echo "one disk: the root"
R=$O/root
mkdir -p $R/{bin,sbin,usr/bin,etc,proc,dev,root,tmp,apps}
install -m 755 $O/made/busybox/busybox_unstripped $R/bin/busybox
install -m 755 $O/made/nugdesk $R/bin/nugdesk
install -m 755 $W/rootfs/sbin/init $R/sbin/init
install -m 755 $W/rootfs/bin/askfirst $R/bin/askfirst
while read -r p; do
  case "$p" in ""|/bin/busybox|/sbin/init|/linuxrc) continue;; esac
  ln -sf /bin/busybox "$R$p"
done < $O/made/busybox/busybox.links
ln -sf nugdesk $R/bin/desktop
for a in Eyes NugMon NugTerm; do ln -sf /bin/nugdesk $R/apps/$a; done
{ printf '\033[H\033[2J'; cat $LOGO; echo; } > $R/etc/banner
cat > $R/etc/rc <<'RC'
cat /etc/banner
echo 'Starting @GAME@. Q in its menu goes to the desktop.'
RC
sed -i "s/@GAME@/$GAME/" $R/etc/rc
cp $W/rootfs/etc/profile $R/etc/profile

echo "one disk: the loader"
python3 -I $HERE/loader.py /floppy/stage2.c $O/made/stage2.c
${P}gcc -m68000 -c -o $O/made/boot.o /floppy/boot.S
${P}ld -Ttext=0 --oformat binary -o $O/boot.bin $O/made/boot.o
K=/src/linux KO=$W/kbuild-onedisk
${P}gcc -m68000 -mno-sep-data -std=gnu11 -Os -ffreestanding -fno-builtin -nostdlib -fno-pic -mstrict-align \
  -fno-store-merging -fno-asynchronous-unwind-tables -D__KERNEL__ -iquote /floppy -I$K/include \
  -I$K/arch/m68k/include -I$KO/include -I$KO/arch/m68k/include/generated -I$K/include/uapi \
  -I$K/arch/m68k/include/uapi -I$KO/arch/m68k/include/generated/uapi \
  -include $K/include/linux/compiler-version.h -include $K/include/linux/kconfig.h -c -o $O/made/stage2.o $O/made/stage2.c
${P}ld -T /floppy/stage2.ld -o $O/made/stage2.elf $O/made/stage2.o $(${P}gcc -print-libgcc-file-name)
${P}objcopy -O binary $O/made/stage2.elf $O/stage2.bin
cp /floppy/bootblock-header.bin /floppy/mkfloppy.py $O/
ls -l $O $R/bin | grep -v -- '->'
