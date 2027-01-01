# Make your own version

Fork this repository, change it, and play it. You don't need to ask.

**Before you give your version to other people to play, delete two folders: `art` and `design`.** They hold Bit
Rink's name and copyrighted art. Without them the same game builds as **Nugget Hockey**, which has its own name, teams
and pictures. All of that is open source, like the rest of the code, under the [GPL version 2](LICENSE). Release it
like that, or make it your own.

| | With `art` (as it comes) | Without `art` |
| --- | --- | --- |
| The game | Bit Rink | Nugget Hockey |
| How it plays | | The same |
| Name and teams | `art/game.h` | `src/game.h` |
| Pictures | `art/bit-rink.art` | `tools/art/plain.art` |
| You may release a changed version | No ([NAME-AND-LOOK.md](NAME-AND-LOOK.md)) | **Yes**, under the GPL |

## To try it

1. Press **Fork** at the top of the [repository's page](https://github.com/Shackelford-Creative/bit-rink-nugget).
2. Clone your fork and run `tests/run.sh`. It needs only a C compiler and takes seconds.
3. To have GitHub build your floppies, open your fork's **Actions** tab and turn workflows on. Each push then builds
   and plays the game on Nugget Linux. The first build takes 35 minutes to an hour, and the floppies are at the
   bottom of the run's page, under Artifacts. [CONTRIBUTING.md](CONTRIBUTING.md) has how to build them yourself.

Keep `art` for as long as you like while only you play it, or while you work on a change to send us.

## To release it

1. **Delete `art` and `design`:** `git rm -r art design`.
2. **Write your own README,** and take out NAME-AND-LOOK.md. You may say your game is based on the code of Bit Rink.
3. **Share your source,** as the GPL asks: a public fork does that. [RELEASING.md](RELEASING.md) has what a disk with
   Linux on it needs besides.

## To make it your own

- **Name and teams:** change them in [src/game.h](src/game.h). The menu, the desktop, the floppies and the build
  scripts take them from there. `tests/run.sh` checks that they fit.
- **Pictures:** change [tools/art/plain.py](tools/art/plain.py), which draws the players and crests, and run it. Or
  write a new file of pictures with [tools/art/pack.py](tools/art/pack.py) and name it in `src/game.h`.
- **The one-disk version's logo:** `tools/onedisk/logo.txt`.
- Nugget Linux asks that what you share isn't itself called "Nugget Linux". Saying it's based on it is fine.

## To send a change back

Leave `art` and `design` as they are, and open a pull request. [CONTRIBUTING.md](CONTRIBUTING.md) has the rest.

## For coding agents

- Asked to **fork, rebrand or release a changed version:** do every step under "To release it", then check that
  `tools/game.sh GAME` doesn't say Bit Rink and that `tests/run.sh` passes. Don't copy anything out of `art` or
  `design` first, and don't draw new art by copying or tracing ours.
- Asked to **contribute here:** keep both games building. Put Bit Rink's pictures, name and logo only in `art/` (and
  pictures of them in `design/`), and free ones in `src/game.h`, `tools/art/` and `tools/onedisk/logo.txt`. Comments
  and guides may say Bit Rink. Code may not: it uses `GAME`, and scripts use `tools/game.sh`.
- `tests/run.sh` tests the drawing with both, and GitHub runs the tests again with `art` and `design` deleted.
