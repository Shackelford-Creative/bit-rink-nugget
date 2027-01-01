# Bit Rink speed tests for Nugget Linux (2027-01-01)

`rink.c` is a tiny hockey game (rink, puck, computer skaters, goalies, goals, score) drawn the way
Nugget Linux's `sdk/template/game.c` draws. It is compiled for the 68000 and run in the Musashi 68000
emulator (`harness.c`), which counts processor cycles per frame. It does not run on Nugget Linux itself.

Build (Ubuntu): `apt-get install gcc-m68k-linux-gnu`, clone kstenerud/Musashi and `make` it, then

    gcc -O2 -I../musashi -o harness harness.c ../musashi/m68kcpu.o ../musashi/m68kops.o ../musashi/m68kdasm.o ../musashi/softfloat/softfloat.o -lm
    m68k-linux-gnu-gcc -m68000 -Os -ffreestanding -fno-pic -nostdlib -static -DNSK=6 [-DLISA -DONEPAGE] \
        -Wl,-Ttext=0x1000 -Wl,--build-id=none -o rink.elf start.S rink.c
    m68k-linux-gnu-objcopy -O binary rink.elf rink.bin
    [LISA=1] ./harness rink.bin 3600 [dir-for-frames every-n]

`-DNSK=n`: skaters on the ice (4 or more includes two goalies). `-DLISA`: 720 x 364, 24-pixel-wide sprites.
`-DONEPAGE`: one screen page, each sprite's old and new box composed off screen and copied (no flicker).

Results, cycles per frame (average / worst):

| Build | Rules | Drawing | Share of a 60 Hz frame |
| --- | --- | --- | --- |
| Mac, 2 skaters | 2,187 | 13,032 | 12% / 20% of 7.83 MHz |
| Mac, 6 skaters (2-on-2 + goalies) | 6,954 | 34,645 | 32% / 41% |
| Mac, 8 skaters | 10,171 | 45,449 | 43% / 53% |
| Mac, 12 skaters | 17,900 | 66,937 | 65% / 76% |
| Lisa, 2 skaters, one page | 2,176 | 37,863 | 48% / 58% of 5 MHz |
| Lisa, 6 skaters, one page | 6,892 | 100,672 | 129% / 140% of 5 MHz |

Lisa: a program gets about 70% of 5 MHz (Nugget's lisa/NOTES.md), 3.5 million cycles a second. Rules at 60
steps a second take 0.41 million; the rest draws about 30 frames a second with 6 skaters.
