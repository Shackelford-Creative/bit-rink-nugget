# The simulated 68000

`MUSASHI=/path/to/musashi tools/sim/run.sh SECONDS LEVEL [OUTDIR EVERY]` builds the whole game for the 68000
and plays it, with made-up key presses, in [Musashi](https://github.com/kstenerud/Musashi) at a Mac Plus's
speed. It prints the frame rate and how long the frames took, and with OUTDIR saves every EVERYth screen.
`SEED=n` changes the key presses, and `PROF=file` with `prof.py` shows where the time goes.

It is not Nugget Linux and not a whole Mac Plus. The screen and Nugget Linux take some of a real one's time:
`SHARE=70` gives the game 70% of the processor, which is a guess and not a measurement.

It stops on a word read or written at an odd address, which a 68000 can't do and modern 68k compilers
sometimes emit.

2027-01-01, 1-on-1 with goalies, five minutes a level, frames a second:

| Level | All of the processor | 70% of it |
| --- | --- | --- |
| Rookie | 56 | 46 |
| Pro | 52 | 37 |
| Legend | 52 | 37 |

The program is 28.7 KB. The menu is up after about a second, and a game starts in about two.
