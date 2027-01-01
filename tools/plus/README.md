# The Macintosh Plus stand-in

`plus.c` is enough of a Macintosh Plus to start Nugget Linux **without Apple's ROM**: the 68000
([Musashi](https://github.com/kstenerud/Musashi)), 4 MB, the screen's two pages, the timers, keyboard, mouse,
serial port and a floppy drive with locked disks. No Apple code is in it or needed: Nugget's kernel does not
call the ROM, and only looks at its version word.

    MUSASHI=/path/to/musashi tools/plus/build.sh
    build/plus IMAGE.bin SECONDS [-s SCRIPT] [-o DIR] [-e EVERY] [-f FROM] [-d DISK.dsk]

IMAGE.bin is Nugget's kernel and its files, as Nugget's `docker/mkimage.sh` makes them. The top of `plus.c` says
what a script can hold: keys, the pointer, clicks, a disk going in, and marks to measure the frame rate from.

What it can't show: sound, writing to a floppy, hard disks, and starting from a real boot floppy (that part is
the ROM's). Its speed comes from the 68000's own cycle counts plus the wait while the screen is being read from
memory, and has not been compared with a real Plus.
