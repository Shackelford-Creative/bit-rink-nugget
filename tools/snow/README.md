# Nugget Linux on Snow's Macintosh Plus

[Snow](https://snowemu.com) (MIT license) imitates an old Macintosh's hardware cycle by cycle. This runs the game
on it to find out how fast a real Mac Plus would be, **without Apple's ROM**: the "ROM" is a few instructions of
our own, which wait while Nugget Linux is put in memory, as Nugget's own script for MAME does.

    tools/snow/build.sh          # needs git and Rust, and about two minutes
    MAC=build/snowplus python3 tests/nugget.py IMAGE.bin build/bit-rink.dsk SCREENS

`build/snowplus` takes the same arguments and scripts as [tools/plus](../plus/README.md), but has no hard disk.

## Two corrections

`realistic.patch` changes Snow in two places where it differed from a real Plus enough to matter here:

- **The memory.** While the screen is being read, the processor has to wait for its turn. Snow checked that once
  an instruction, so an instruction that touches memory several times went too fast. Now every access waits.
- **The keyboard.** Asked for a key, a real keyboard waits a quarter of a second before it answers "none". Snow's
  answered at once, so Nugget kept asking, which took about 7% of the processor.

## Results, 2027-01-01

Ninety seconds of play each. Pictures a second:

| Game | tools/plus | Snow as it comes | Snow, corrected |
| --- | --- | --- | --- |
| 2-on-2, Rookie | 30.1 | 35.7 | 23.7 |
| 2-on-2, Pro | 28.9 | 35.7 | 22.4 |
| 2-on-2, Legend | 28.4 | 34.4 | 22.3 |
| 1-on-1, Legend | 49.3 | 48.4 | 43.6 |

The two count differently. `tools/plus` counts every page shown; Snow's count leaves out a picture that is the same
as the one before. Counted Snow's way, `tools/plus` shows about 26 in 2-on-2 on Pro and not 29. So a real Plus
probably shows 22 to 26 in 2-on-2, under the goal of 30. Only a real one can say:
[issue 2](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/2).
