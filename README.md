# Bit Rink for Nugget Linux

Bit Rink, the retro hockey game, in black and white for 1980s Macintoshes and the Apple Lisa, running
[Nugget Linux](https://github.com/ActionRetro/nugget-linux). Bit Rink was created by Shackelford
Creative.

**Play the full game today on current generation hardware:** [on the web](https://bitrinkhockey.com) or
[on the App Store](https://apps.apple.com/app/bit-rink/id6834994766) for iPhone, iPad, Mac, Apple Watch and
Apple TV.

![Bit Rink on Nugget Linux: opening from its floppy, the menu, a 2-on-2 game, and a goal](design/screens/on-nugget-linux.png)

**[Download the floppy image](https://github.com/Shackelford-Creative/bit-rink-nugget/releases)**, free. It plays from the menu to the box score on
Nugget Linux, on an emulated Macintosh Plus, SE and Classic, and from version 0.2.0 on an emulated Lisa. Nobody has played it on a real one yet:
[you could be the first](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9).

## What works

| | |
| --- | --- |
| Done | 1-on-1, and 2-on-2 with a teammate, passing and goalies; Rookie, Pro and Legend; three 1-minute periods and sudden-death overtime, then a shootout; a shootout by itself; fourteen teams with their crests; a box score after each game, and your saved record; pulling the goalie; sticks that break, glass that shatters and pucks over it; face-offs, slap shots, poke checks; short beeps and a tune for each goal, or no sound; running from a floppy and from a hard disk |
| The Lisa | The same game, without sound. It's built and comes with version 0.2.0 |
| Speed | On the Macs the goal is 30 frames a second. 1-on-1 is over it. 2-on-2 is just under, at 27 to 30 in our emulators. On the Lisa the goal is 15, and our emulated one shows 18 in 2-on-2 and 31 in 1-on-1. T in the menu measures it on yours |

[PLAN.md](PLAN.md) is the whole plan, with the reasons.

## What it runs on

| Machine | Nugget Linux to use |
| --- | --- |
| Macintosh Plus, SE or Classic with 4 MB | Its two-disk set, or its hard disk version. Its single 800K disk can't open other floppies, so the game doesn't work with it. |
| Lisa 2/10 with 2 MB | Its hard disk for the Lisa, `nugget-lisa.image` |
| Faster Macs, the PowerPC 601 card, the NeXTstation | Maybe later, with more to see and hear and the same rules |

## How to play

Put the floppy in once Nugget Linux's desktop is up, open its icon, open **Games**, and open **Bit Rink**. To
keep it, drag Bit Rink into the Games folder on your hard disk: it is then in the Apps menu, under Games.

**On a Lisa** the game has to be put on the disk image first, on a modern computer with Python 3. Unpack
`bit-rink-lisa.zip` from the release, and in its folder run

    python3 add.py nugget-lisa.image

That writes a new image with the game in its Games folder, and leaves yours as it was. Start the Lisa from the new one,
and open **ProFile**, **Games** and **Bit Rink**. `nugget-lisa.image` is Nugget Linux's: look for it with
[its releases](https://github.com/ActionRetro/nugget-linux/releases), or make it with its `lisa/make-lisa.sh`.

| Key | What it does |
| --- | --- |
| Arrows, or W A S D | Skate. (On a Lisa the arrows are on the keypad) |
| Space | Shoot, or poke at the puck. Hold it for a slap shot. Tap it fast at a face-off |
| X | Pass (2-on-2) |
| C | Call for a pass back (2-on-2) |
| G | Pull your goalie for an extra skater, in the last 30 seconds of the 3rd when you're behind |
| P | Pause. (On a Lisa, so does a click) |
| M | Sound off, or on again, in the menu and while you play. (The Lisa has no sound) |
| B | In the menu, after a game: its box score again |
| T | In the menu: a one-minute speed test, the same game on every machine. On a real Mac, please send us a photo of the result |
| Q | Quit: once to the menu, twice to the desktop |

On the menu, up and down move between the rows: your team, the CPU's, the game and the level. Left and right change
the one the arrow points at.

After a game comes its box score, with your record on that level. The record is saved on the disk your Nugget Linux
apps are on. When that disk is locked, it starts over each time.

A game still tied after overtime goes to a shootout, which is also in the menu by itself: five tries each, then
sudden death. You skate in by yourself. Hold Space and let go to shoot: steer left or right as you do to pick that
corner, or neither to go between the goalie's pads. Then you're the goalie, and the arrows move you.

A hard shot can break the stick: a picture of it over a player means they have none for a few seconds. They can
skate and block, but not shoot or pass. A hard, high shot can break the glass behind a net. Play stops while a crew
puts in new glass. Skip that with Space and the gap stays, and the puck can fly out through it.

## Build it and test it

The rules, drawing and menu build and test on any modern computer with a C compiler, in seconds:

    tests/run.sh

Making the floppy needs Docker and Nugget's tools. [CONTRIBUTING.md](CONTRIBUTING.md) goes through it, and
GitHub builds the floppy from every push too.

## Help

Contributions are welcome, and you don't need an old computer to make one. Start with
[CONTRIBUTING.md](CONTRIBUTING.md). If you do have one,
[testing on it](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9) helps most of all.

## Find your way around

| Path | What it is |
| --- | --- |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | How the code fits together, and why it is the way it is |
| [CONTRIBUTING.md](CONTRIBUTING.md) | How to build, test and send a change |
| [AGENTS.md](AGENTS.md) | The rules for coding agents, which people follow too |
| [PLAN.md](PLAN.md) | The plan and design |
| [CHANGELOG.md](CHANGELOG.md) | What changed in each version |
| [RELEASING.md](RELEASING.md) | How versions are numbered (SemVer) and released |
| [FORKING.md](FORKING.md) | How to make your own version |
| [art/](art/README.md) | Bit Rink's name and copyrighted pictures, all in one place |
| [NAME-AND-LOOK.md](NAME-AND-LOOK.md) | What you may do with the name and the art |
| `src/` | The game |
| [tests/](tests/README.md) | The tests, and how the rules compare with Bit Rink's |
| [tools/](tools/README.md) | The emulators, the disk builders and the art maker |
| [design/](design/README.md) | Mockups and screenshots |

## Credits and license

Bit Rink was created by Shackelford Creative. Nugget Linux is by Action Retro. This project is not
part of Nugget Linux and is not endorsed by it.

Bit Rink is free to play, copy and share. The code is open source, under the GNU General Public License version 2
([LICENSE](LICENSE)), as Nugget Linux's app library is. The art (the players, crests and title) is copyright
Shackelford Creative, LLC, and "Bit Rink" is its trademark: if you share a changed version, give it its own name
and pictures. [FORKING.md](FORKING.md) makes that quick: delete two folders, and the same game builds as
Nugget Hockey, which is open source to the last picture. Official Nugget Linux releases may include the game as it is. [NAME-AND-LOOK.md](NAME-AND-LOOK.md) has the details. The Apple and web
versions are separate, and none of this covers them.

ROM files are not included and must not be added. The emulators here need none.
