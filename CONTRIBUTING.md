# Contributing

Thank you for helping. Contributions of every size are welcome: a fix, a picture, a faster way to draw, a test
on a real Macintosh, or a clearer sentence.

## Ways to help

| If you have | You could |
| --- | --- |
| A real Mac Plus, SE, Classic or Lisa | Take one of the [hardware tests](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9) |
| Any computer with a C compiler | Work on the rules, the drawing or the menu. No emulator needed |
| 68000 experience | Make drawing faster. 2-on-2 is just under its goal of 30 frames a second |
| A good eye | Improve the black and white art ([art/](art/README.md)) |

For something big, or anything that changes how the game plays, please open an issue first, so that no work is
wasted.

## Get started

You need git and a C compiler (`cc`).

    git clone https://github.com/Shackelford-Creative/bit-rink-nugget
    cd bit-rink-nugget
    tests/run.sh

That builds and runs the unit tests in a few seconds. Most changes need nothing more.

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) says where everything is. In short: `src/engine.c` is the rules (`src/shootout.c` the shootout's),
`src/draw.c` the rink and play, `src/screens.c` the menu and the box score, `src/main.c` the menu and the loop, `src/plat_mac.c` the Macintosh, and `src/plat_lisa.c` the Lisa.

## Go further

Each step is optional, and GitHub runs all of them for you.

**Whole games on a simulated 68000**, to see the frame rate. Needs `m68k-linux-gnu-gcc` (Debian and Ubuntu:
`gcc-m68k-linux-gnu`) and [Musashi](https://github.com/kstenerud/Musashi), built with `make`:

    MUSASHI=/path/to/Musashi tools/sim/run.sh 60 1

**The real thing, on Nugget Linux.** Needs Docker, about 15 GB, and about an hour the first time, because it
builds Nugget Linux from its source:

    tools/nugget/build.sh ~/nugget-kit
    python3 -m venv build/venv && build/venv/bin/pip install machfs==1.3
    PATH="$PWD/build/venv/bin:$PATH" tools/nugget/app.sh ~/nugget-kit
    MUSASHI=/path/to/Musashi tools/plus/build.sh
    build/venv/bin/python tests/nugget.py ~/nugget-kit/image.bin build/bit-rink.dsk build/screens

The floppy is `build/bit-rink.dsk`. `tests/nugget.py` starts Nugget Linux, opens the game from the floppy, plays
it, and keeps the screens in `build/screens`. No Apple ROM is needed for any of this.

The same build makes the Lisa's version, `build/bit-rink-lisa.zip`. To play that on an emulated Lisa (needs Rust):

    tools/snow/build.sh
    python3 tests/lisa.py build/lisa/disk.image build/screens-lisa

**Without Docker,** push to your fork: if you turn on Actions there, its "Nugget Linux" run keeps the floppy and
the screens for you to download.

## The rules of the house

- **Same game, different look.** The rules match the [web](https://bitrinkhockey.com) and
  [App Store](https://apps.apple.com/app/bit-rink/id6834994766) versions. A machine may change how the game looks
  and sounds, never how it plays.
- **A test with every change** to the rules, the drawing or the menu. For a bug, write the failing test first.
- **Say it in the changelog.** If players would notice the change, add a line to [CHANGELOG.md](CHANGELOG.md).
  Versions follow SemVer: [RELEASING.md](RELEASING.md) says which number goes up.
- **Whole numbers only,** and no division or 32-bit multiplication in anything that runs every frame. A 68000 is
  slow at both.
- **The rules never touch the machine.** `engine.c` and `shootout.c` know nothing of screens, keys or sound.
- **Never add a ROM file, or a disk image with someone else's software on it.**
- **Only send what you may give away.** Code is published under the [GPL version 2](LICENSE), and you also let
  Shackelford Creative use it in the other versions of Bit Rink. Pictures go on the art terms.
  [NAME-AND-LOOK.md](NAME-AND-LOOK.md) has both.
- **A license line at the top of a new file:** `SPDX-License-Identifier: GPL-2.0-only`, as the others have.

## Send it

1. Fork the repository and make a branch.
2. Make the change, and run `tests/run.sh`.
3. Open a pull request, and say what you ran and what you could not.

GitHub runs the tests on it. If it is your first time here, they wait until a maintainer starts them. A
maintainer reads every pull request and merges it, and you don't need to have run every step above.

Used a coding agent? That's fine. Point it at [AGENTS.md](AGENTS.md), read what it wrote, and say so in the pull
request.

Please be kind. People of all ages play this game.
