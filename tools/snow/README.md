# Nugget Linux on Snow's Macintosh Plus, SE, Classic and Lisa

[Snow](https://snowemu.com) (MIT license) imitates an old Macintosh's hardware cycle by cycle. This runs the game
on it to find out how fast a real Mac Plus would be, **without Apple's ROM**: the "ROM" is a few instructions of
our own, which wait while Nugget Linux is put in memory, as Nugget's own script for MAME does.

    tools/snow/build.sh          # needs git and Rust, and about two minutes
    MAC=build/snowplus python3 tests/nugget.py IMAGE.bin build/bit-rink.dsk SCREENS

`build/snowplus` takes the same arguments and scripts as [tools/plus](../plus/README.md), but has no hard disk. It
can do three things more:

- `MODEL=SE` or `MODEL=Classic` in front: that Mac and not a Plus, with its own keyboard and mouse (Apple Desktop
  Bus), memory timing and floppy drive.
- `-w DISK.dsk` in place of `-d`: a floppy that isn't locked. What Nugget writes on it is in the file afterward.
- `-a SOUND.wav`: what the speaker played. This one runs slower.

## The Lisa

    MODEL=Lisa build/snowplus nugget-lisa.image SECONDS -s SCRIPT -o DIR

`nugget-lisa.image` is the hard disk that Nugget's `lisa/make-lisa.sh` makes, with the game added by
[tools/lisa/add.py](../lisa/README.md). It's started from a copy: `-w FILE.image` keeps the disk as it was at the end. It reaches the desktop in about 65 seconds of the Lisa's time, 4 of yours.
The start-up code is ours here too: the memory map, and the one routine that Nugget's kernel asks the ROM for.
`realistic.patch` lets Snow put a ProFile on a Lisa 2/10, which is what Nugget expects there.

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
as the one before, as when little is moving. The game's own speed test (T in the menu) counts every page on both, over
the same half minute of each game on Pro:

| The speed test | tools/plus | Snow, corrected |
| --- | --- | --- |
| 2-on-2 | 32.1 | 30.6 |
| 1-on-1 | 53.6 | 52.6 |

So the two agree within 5%. Ordinary 2-on-2 is a little busier than the test: 28 to 30 on `tools/plus`, and by the
same 5%, about 27 to 29 on Snow. That is just under the goal of 30. Only a real Plus can say:
[issue 2](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/2).

The three Macs, with the game as it was later that day (teams, crests, broken sticks and glass, and the extra
skater), Snow corrected:

| | Plus | SE | Classic |
| --- | --- | --- | --- |
| The speed test, 2-on-2 | 28.7 | 29.0 | 29.0 |
| The speed test, 1-on-1 | 51.6 | 49.9 | 49.6 |
| 2-on-2 as played, repeated pictures left out | 21.6 | 21.0 | 21.9 |

The goal, save and other tones are in the recordings from all three, at the right pitch.

The Lisa, 2027-01-02, by the game's own speed test (the goal is 15):

| | Lisa 2/10 |
| --- | --- |
| The speed test, 2-on-2 | 18.2 |
| The speed test, 1-on-1 | 31.0 |
| Memory free with the game in play | 32 KB |

Snow's Lisa has had no correction here, and its memory timing hasn't been compared with a real one's.
