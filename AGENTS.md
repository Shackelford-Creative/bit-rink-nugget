# Agent instructions

This repository holds Bit Rink for Nugget Linux: a black and white version of the retro hockey game
Bit Rink, written in C for very old computers. Read [README.md](README.md),
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [PLAN.md](PLAN.md) first.

It follows the Testing section of the
[Shackelford Creative Code Standard v1.1](https://github.com/Shackelford-Creative/shackelford-creative-apps/blob/main/CODE-STANDARD.md#testing),
like every repository in the `Shackelford-Creative` organization: unit tests first, and a bug gets a failing
test before its fix. Work on local machines follows its
[Keep local work on GitHub](https://github.com/Shackelford-Creative/shackelford-creative-apps/blob/main/CODE-STANDARD.md#keep-local-work-on-github)
and [Clean up disk space](https://github.com/Shackelford-Creative/shackelford-creative-apps/blob/main/CODE-STANDARD.md#clean-up-disk-space) rules.

Those links may not open for outside contributors. [CONTRIBUTING.md](CONTRIBUTING.md) has everything they need.

## Quick reference

| To | Run |
| --- | --- |
| Run the unit tests (seconds, needs only `cc`) | `tests/run.sh` |
| Compare game scores with Bit Rink's | `tests/run.sh balance 1500` |
| Measure on a simulated 68000, Pro level | `MUSASHI=dir tools/sim/run.sh 60 1` |
| Build Nugget Linux, then the floppy (Docker) | `tools/nugget/build.sh DIR`, then `tools/nugget/app.sh DIR` |
| Play it on Nugget Linux | `tests/nugget.py IMAGE.bin build/bit-rink.dsk SCREENS` |
| Play it on an emulated Lisa (after `tools/snow/build.sh`) | `tests/lisa.py build/lisa/disk.image SCREENS` |

- `art/bit-rink.art` and `tools/art/plain.art` (and the Lisa's, `*-lisa.art`), `src/font.h` and `src/tables.h` are made by scripts (`art/mkart.py`,
  `tools/art/plain.py`, `tools/art/mkfont.py`, `src/mktables.py`). Change those, or `art/crests.txt` for a crest.
- A change to what is documented changes the document in the same commit: README.md for players,
  CONTRIBUTING.md for how to build, docs/ARCHITECTURE.md for how it works, PLAN.md for what is planned.
- Versions follow SemVer. A change players would notice adds a line to CHANGELOG.md, and may raise the version in
  `src/version.h`: see [RELEASING.md](RELEASING.md).
- Report a speed with the tool that measured it. None of them is a real Macintosh.
- `main` takes changes by pull request only, with the tests passing.

## Rules for this game

- **Same game, different look.** The rules, modes, periods and difficulty levels match Bit Rink. A machine
  may change how the game looks and sounds, never how it plays. Where hardware forces a difference in play,
  stop and ask the owner.
- **The current game is the template.** Screens, layout, lettering and art start from Bit Rink's standard
  look and are reworked into black and white, so the two look related. Show mockups before building new art.
- **Two required systems.** Every change must work on the Macintosh Plus, SE and Classic with 4 MB
  (Nugget's two-disk set or its hard disk version: its single 800K disk can't open other floppies) and on the
  Lisa 2/10 with 2 MB. Faster machines only add to the look and sound.
- **The rules never touch the machine.** Rule code knows nothing about screens, keys or sound, and builds
  and runs its tests on any modern computer.
- **Whole-number maths.** No floating point in the game. Avoid division and 32-bit multiplication in
  anything that runs every frame.
- **Budgets.** On the Lisa: program up to 88 KB, a 16 KB data block, up to 33 KB taken at the start in pieces of
  32 KB or less, and 24 KB or more left free while playing (PLAN.md, The Lisa version). Check
  `tools/speedtest` style cycle counts before and after changes to drawing or rules.
- **Never commit ROM files or disk images that contain someone else's software.** Each tester supplies
  their own ROMs. `.gitignore` lists the usual names.
- **The name and the art stay Shackelford Creative's** ([NAME-AND-LOOK.md](NAME-AND-LOOK.md)); the code is GPL
  version 2 only, with `SPDX-License-Identifier: GPL-2.0-only` at the top of each file. Don't add art from anywhere
  else, and keep the two apart: copyrighted pictures, the name and the teams only in `art/` (and pictures of
  them in `design/`), code elsewhere, which uses `GAME` and `tools/game.sh` for the name. Never compile a picture into the program:
  it reads `art/bit-rink.art`, which the build puts at the end of its file.
- **Forks are welcome and stay easy** ([FORKING.md](FORKING.md), for people and agents). Without `art/` and `design/`
  the same game builds as Nugget Hockey, whose name, teams and pictures are all open source and made from nothing of
  Bit Rink's. Keep both building and passing. Asked to release a changed version, follow FORKING.md.
- **Player-facing words** call Bit Rink a retro hockey game.

## Who does what

The owner's rule (2027-01-01): design and planning are done with Claude Fable, and building with Claude Opus.
PLAN.md is the design the build follows. If the build needs a design change, stop and have the plan changed
first.

## Unit tests

The owner prefers unit tests (2027-01-01). Anything that can be tested on a modern computer is tested there, in
`tests/`, before any emulator: the rules, the drawing, the menu, and each machine's part against a made-up
Nugget Linux. Emulators are for what only they can show, such as speed and the real screen and keyboard.

The owner's rule (2027-01-01): tests run on GitHub Actions. `.github/workflows/tests.yml` runs them on every
push; a new test belongs there too, and a red run is fixed before anything else is built.

## Testing on the target systems

A change passes only when it passes on every system in PLAN.md's Testing table. A system that cannot be run
is a failure, not a skip: say so in the pull request.
