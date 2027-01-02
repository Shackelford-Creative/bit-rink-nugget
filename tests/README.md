# Tests

`tests/run.sh` runs the unit tests on this computer. It needs only a C compiler and Python 3, and takes about 20 seconds.

| File | What it tests |
| --- | --- |
| `test.c` | The rules: the maths, the boards and nets, goals, skating, shots, poke checks, saves, and 180 whole games |
| `test_draw.c` | The drawing, on a made-up machine: that what is redrawn a bit at a time is exactly what a clean drawing is, that nothing is drawn past the edge of the screen, and the players, scoreboard and menu |
| `test_main.c` | The menu, pausing, quitting, the speed of play at any frame rate, and the controls when the ends switch |
| `test_draw_lisa.c` | The same for the Lisa's drawing: one page, in a window on a wider screen |
| `test_main_lisa.c` | `test_main.c` as the Lisa has it, and something coming over the window |
| `test_mac.c` | The Macintosh part, against a made-up Nugget Linux: the keys, the two pages, and giving the screen back |
| `test_lisa.c` | The Lisa part, the same way: that the keys it changes always go back, the ones held and typed, its window, pictures and memory |
| `test_add.py` | `tools/lisa/add.py`, on made-up Lisa disks |

`SANITIZE="-fsanitize=address,undefined -fno-sanitize=shift,alignment" tests/run.sh` also looks for stray
memory use.

`tests/run.sh narrow` also runs the rules under clang's check for numbers cut short. Places on the ice are 16 bits,
which hold up to 127.99 units, and the rink is 104 long: a sum that goes past the end would come out on the other side.

`tests/run.sh balance [games]` also plays full 1-on-1 games with Bit Rink's own test player on your side and
prints the scores. Set beside the same table from Bit Rink's engine (`GameEngine.swift` at `86d334d`, 1,500
games a level, built on Linux; the C rules, 3,000 games a level; 2027-01-01):

| Level | Engine | Won | Lost | Tied | Goals a game | Shots a game | Draws won |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Rookie | Bit Rink | 86.0% | 11.3% | 2.7% | 3.67 to 1.27 | 3.7 to 1.3 | 59% |
| | This one | 90.1% | 8.3% | 1.6% | 4.26 to 1.36 | 4.3 to 1.4 | 62% |
| Pro | Bit Rink | 30.6% | 34.9% | 34.5% | 0.70 to 0.65 | 7.6 to 8.8 | 26% |
| | This one | 31.1% | 34.8% | 34.0% | 0.65 to 0.64 | 6.8 to 9.3 | 30% |
| Legend | Bit Rink | 14.2% | 61.9% | 23.9% | 0.55 to 1.26 | 7.9 to 16.7 | 12% |
| | This one | 16.7% | 62.1% | 21.3% | 0.58 to 1.25 | 5.9 to 17.7 | 15% |

2-on-2, with a teammate, passing and goalies, over 3,000 games a level here and 1,500 of Bit Rink's:

| Level | | You win | You lose | Tied | Goals a game | Shots a game | Face-offs won |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Rookie | Bit Rink | 79.5% | 10.5% | 10.0% | 1.89 to 0.47 | 25.4 to 3.5 | 62% |
| | This one | 83.1% | 8.4% | 8.6% | 2.38 to 0.51 | 21.0 to 3.2 | 66% |
| Pro | Bit Rink | 44.9% | 37.9% | 17.3% | 1.17 to 1.02 | 20.1 to 12.9 | 28% |
| | This one | 47.6% | 34.6% | 17.8% | 1.44 to 1.03 | 17.2 to 11.6 | 32% |
| Legend | Bit Rink | 29.5% | 61.4% | 9.1% | 1.15 to 1.88 | 19.9 to 23.5 | 12% |
| | This one | 25.0% | 63.6% | 11.4% | 1.32 to 2.00 | 15.2 to 22.7 | 16% |

To keep up on a Macintosh Plus, 2-on-2 moves its skaters and goalies two steps at a time, 30 times a second;
the puck still moves 60 times a second.

Both tables include pulled goalies. This test player never pulls its own, and the CPU does.

"Tied" is after overtime, before the shootout that settles it. The shootout, with the test players of Bit Rink's
own shootout test on your side (`ShootoutEngine.swift`, 2,000 a level; here 1,500, in `tests/run.sh` every time,
which fails if the goals are 4 points off):

| Level | | Your tries that score | The CPU's | You win |
| --- | --- | --- | --- | --- |
| Rookie | Bit Rink | 58.1% | 13.8% | 97.1% |
| | This one | 57.8% | 12.5% | 97.0% |
| Pro | Bit Rink | 30.3% | 49.4% | 23.5% |
| | This one | 30.6% | 49.9% | 22.6% |
| Legend | Bit Rink | 22.2% | 56.6% | 9.1% |
| | This one | 22.4% | 57.8% | 7.7% |

The chances of a broken stick, of broken glass and of a puck over it are Bit Rink's, and the unit tests measure
them. The crew that puts the glass in isn't drawn.

GitHub Actions runs all of these on every push (`.github/workflows/tests.yml`), with five simulated minutes a
level on the 68000 (`tools/sim`), which fails under 30 frames a second.

## On Nugget Linux itself

    tests/nugget.py IMAGE.bin build/bit-rink.dsk SCREENS

plays the game on Nugget Linux in our small Macintosh Plus ([tools/plus](../tools/plus/README.md)): opened from its
floppy, 2-on-2 on each level, 1-on-1 on Legend and a shootout on Pro, quit and started again, then dragged to a hard disk and opened
from Nugget's Apps menu with no floppy in. It keeps the screens, and fails if the game isn't there when it should
be or gets slower than it is now.

With `MAC=build/snowplus` it plays on [Snow's](../tools/snow/README.md) Macintosh Plus instead, and with `MODEL=SE`
or `MODEL=Classic` on that one. There it has no hard disk, but it does have an unlocked floppy: the record has to be
on it after a game, and read from it the next time.

    tests/lisa.py build/lisa/disk.image SCREENS

plays the Lisa's version on Snow's Lisa 2/10, opened from the hard disk: the speed test, and the memory it says is left
(24 KB or more); 2-on-2 and 1-on-1; P while a direction is held; a menu over the window; a whole shootout; quitting and
starting again; the record, after starting the Lisa again from the disk as it was left; and what it says with no pictures.

[tools/nugget](../tools/nugget/README.md) makes the images and the floppy. GitHub Actions does all of it on every
push (`.github/workflows/nugget.yml`) and keeps the floppy and the screens with the run.

Not tested by anything here: a real machine, and Nugget's own hard disk image for the Mac. The sound has been checked
by hand, in a recording from Snow (`-a`), and has not been heard on a real Mac.
