# Bit Rink for Nugget Linux

A black and white version of [Bit Rink](https://bitrinkhockey.com), the retro hockey game, for very old
computers running [Nugget Linux](https://github.com/ActionRetro/nugget-linux).

**Status: being built. There is no disk to download yet.** 1-on-1 works, from the menu to the final horn, on
a simulated 68000 processor. It has not run on Nugget Linux yet. The plan is in [PLAN.md](PLAN.md).

![Four screens of the game so far](design/screens/first-playable.png)

## What it will be

The same game as Bit Rink, by the same rules, drawn in black and white:

- 1-on-1, and 2-on-2 with a teammate and goalies
- Three 1-minute periods, sudden-death overtime, then a shootout
- Rookie, Pro and Legend computer opponents
- Fourteen teams, each with its crest
- The same upright rink and the same screens as the current game

## Machines

| | Machine | Notes |
| --- | --- | --- |
| Minimum | Lisa 2/10, 2 MB | 720 x 364 black and white, no sound |
| Stated by Nugget Linux | Macintosh Plus, SE or Classic, 4 MB | 512 x 342 black and white, short beeps |
| Later, optional | 68030 and 68040 Macs, the PowerPC 601 card, NeXTstation Color | More frames, more animation, color where the machine has it |

The game starts from the Lisa's version and adds to the look and sound on stronger machines. The rules are
the same on all of them.

## What is in this repository

| Path | What it is |
| --- | --- |
| [PLAN.md](PLAN.md) | The plan and design |
| `src/engine.c`, `src/fixed.c` | The rules, which know nothing of the machine |
| `src/draw.c`, `src/main.c` | The screens, and the game from the menu to the final horn |
| `src/plat.h`, `src/plat_mac.c` | What a machine does for the game, and the Mac Plus's part (not run yet) |
| `tests/` | The unit tests, and how the rules compare with Bit Rink's |
| `tools/sim/` | Runs the game on a simulated 68000 and measures it |
| `tools/art/` | Makes the players' pictures (`src/art.h`) from Bit Rink's shapes |
| `design/mockups/` | Mockups of the main menu and a game on a Mac Plus, beside the current game |
| `design/tools/` | The scripts that made the mockups |
| `tools/speedtest/` | A tiny rink test that counts 68000 processor cycles per frame |
| [AGENTS.md](AGENTS.md) | Rules for coding agents working here |

## The speed test

`tools/speedtest` holds a small hockey game (rink, puck, computer skaters, goalies, goals, score) compiled
for the 68000 and run in a processor simulator that counts cycles. It does not run on Nugget Linux itself.
See [tools/speedtest/README.md](tools/speedtest/README.md) for how to build it and for the results.

In short: on the Mac Plus, 2-on-2 with goalies uses about a third of the processor at 60 frames a second.
On the Lisa, the same game has room for about 30 frames a second by cycle count.

## Credits and license

Bit Rink is by Shackelford Creative. Nugget Linux is by Action Retro; this project is not part of Nugget
Linux and is not endorsed by it.

The game links Nugget Linux's app library, which is under the GNU General Public License version 2, so this
repository is under the same license: see [LICENSE](LICENSE). The Apple and web versions of Bit Rink are
separate and are not covered by it.

ROM files are not included and must not be added. The Mac Plus stand-in in `tools/plus` needs none; other
emulators do, and each tester supplies their own.
