# The Macintosh Plus stand-in

`plus.c` is enough of a Macintosh Plus to start Nugget Linux **without Apple's ROM**: the 68000
([Musashi](https://github.com/kstenerud/Musashi)), 4 MB, the screen's two pages, the timers, keyboard, mouse,
serial port and a floppy drive with locked disks. No Apple code is in it or needed: Nugget's kernel does not
call the ROM, and only looks at its version word.

    MUSASHI=/path/to/musashi tools/plus/build.sh
    build/plus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk]

IMAGE.bin is Nugget's kernel and its files, as Nugget's `docker/mkimage.sh` makes them. The top of `plus.c` says
what a script can hold: keys, the pointer, clicks, a disk going in, and marks to measure the frame rate from.

IMAGE.bin can also be an 800K disk that starts a Mac by itself, such as Nugget Linux's single disk: its own loader runs,
and the three ROM calls it makes are done by the stand-in.

It also has a SCSI hard disk: `-h DISK.hda`. `mkhd.py` makes one laid out like Nugget's own, to test installing on.

`PROF=FILE` in front writes where the processor's time went, and `prof.py` turns that into a list of functions.

What it can't show: sound, writing to a floppy (Snow's can do both), starting from a hard disk, and the ROM's own
part of starting from a floppy. Its speed comes from the 68000's own cycle counts plus the wait while the screen is
being read from memory. It is within 5% of [Snow's](../snow/README.md), and neither has been compared with a real Plus.
