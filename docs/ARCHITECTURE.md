# How it fits together

For anyone about to change the code, person or agent. [PLAN.md](../PLAN.md) says what is being built and why;
this page says how the code does it today.

## The parts

    main.c       the menu and the game loop
      |-- engine.c   the rules           (whole-number maths in fixed.c)
      |     `-- shootout.c   the shootout's
      |-- draw.c     the rink and play   (pictures in art/bit-rink.art)
      |-- screens.c  the menu, the box score, the speed test's results
      `-- plat.h     what a machine does for the game
            |-- plat_mac.c    Mac Plus, SE and Classic, through Nugget Linux
            |-- plat_lisa.c   the Lisa 2/10, through Nugget Linux
            `-- nugget.c      what those two share

| File | What it does | May use |
| --- | --- | --- |
| `src/engine.c`, `engine.h` | Skating, the puck, shots, passes, saves, face-offs, periods, the computer's skaters and goalies. All of its state is in one `struct game`, `G` | `fixed.h` only |
| `src/shootout.c`, `rules.h` | The shootout: whose try it is, the shooter, the goalie, the count. It uses `G`'s own skater, goalies and puck, so the drawing needs little that's new. `rules.h` is what it shares with `engine.c` | `engine.h` |
| `src/fixed.c`, `fixed.h` | Distances, speeds, directions, square roots and random numbers, in whole numbers | Nothing |
| `src/draw.c`, `draw.h` | Draws `G` in black and white on a page of memory. It never changes `G` | `engine.h`, `plat.h` for memory and sizes |
| `src/screens.c`, `paint.h` | The screens where nothing moves, the teams, and what is picked. `paint.h` is the plain drawing it shares with `draw.c`. Kept apart because `draw.c` is compiled for speed, which makes it bigger | `engine.h`, `draw.h` |
| `src/main.c` | Keeps the record. Reads keys, runs the rules, asks for the drawing, and turns events into beeps and tunes | All of them |
| `src/plat_mac.c` | The screen's two pages, the keys, the clock, beeps and tunes | Nugget Linux's library |
| `src/plat_lisa.c` | The same for the Lisa: a window, the clock, the keys to hold, and its memory. No sound | Nugget Linux's library |
| `src/nugget.c`, `nugget.h` | What any Nugget Linux machine does alike: the saved record, and the window that says why the game can't start | Nugget Linux's library |
| `art/bit-rink.art` | The pictures of the players and crests. Not part of the program: the build puts them at the end of its file (`tools/nugget/add-art.py`) and the game reads them at the start. **Made by** `art/mkart.py` and `art/crests.txt`, and with it `art/bit-rink-lisa.art`, the Lisa's, which stays a file of its own | |
| `src/font.h` | The 5 x 7 letters, and the Lisa's 5 x 5. **Made by** `tools/art/mkfont.py` from `font.txt` and `font-lisa.txt` | |
| `src/game.h` | The name, the teams' names, and which pictures. From `art/game.h` when that is there (Bit Rink), and otherwise its own (Nugget Hockey, all open source: [FORKING.md](../FORKING.md)). `tools/game.sh` reads the same for scripts | |
| `src/tables.h`, `tables_draw.h` | Lookup tables. `tables.h` is **made by** `src/mktables.py` | |

To bring the game to another machine, write another `plat_*.c`. The drawing knows two shapes of screen, chosen when it's
compiled (`-DLISA`): see below. Nothing else should need to know.

## A frame

1. `plat_ticks` says how many 1/60 second steps have passed since the last frame.
2. `engine_step` runs once for each, up to 6, so a game lasts as long on a slow machine as on a fast one.
3. `G.events` says what happened in the step, and `main.c` beeps or plays a tune for it.
4. `draw_game` draws on the page that isn't shown, and `plat_flip` shows it at the next screen refresh.

## The rules

- **Units.** The rink is 84 by 104 units, as in Bit Rink. `fixed.h` explains `fx`, `pos`, `vel` and `unit`.
- **Who's who.** Skater 0 is you. In 2-on-2, skater 1 is your teammate, and 2 and 3 are the computer's. You
  attack the top net, and the ends switch each period only on the screen: `main.c` and `draw.c` turn it round.
- **Where it came from.** It is a rewrite in C of Bit Rink's engine, which is in Swift and decimals. The results
  are close and not identical; [tests/README.md](../tests/README.md) has both side by side. Bit Rink's source is
  private, so ask in an issue if you need to know how something should play.
- **An extra skater.** A side that pulls its goalie gets one more, always the last in `G.sk`, so nobody else's
  number changes. Go through a side's skaters with `EACH`, never by counting from 0 to `G.n`.
- **Two steps at a time.** In 2-on-2, skaters and goalies move two steps on every other step, which saves time
  on a Mac Plus. The puck moves on every step.

## Drawing

- The screen is a bit a pixel, 1 is black, 64 bytes a line. The rink is 252 x 312, three pixels to a unit.
- The whole screen is drawn once into memory. Each frame puts back what was under each player, from that, and
  draws the players again. `tests/test_draw.c` checks that this always ends up the same as drawing afresh.
- Each player's picture is kept ready-shifted for the eight places it can start in a byte, so that drawing one
  is only masks and writes.

## The Lisa

`-DLISA` builds the Lisa's version. The rules are compiled the same: only `draw.c`, `screens.c`, `main.c` and `plat.h` ask.

- **Rows.** A Lisa's pixels are half again as tall as they are wide. So everything has two rows where the Mac has three.
  The screens are laid out once, in the Mac's rows, and `paint.h`'s `DOWN` and its capital-letter calls (`RECT`, `TEXT`)
  take them down. The art scripts do the same to the pictures, and the letters are drawn for it.
- **One page.** The window is drawn on as it shows. Players are drawn in a copy of the rink in memory (`work`), and what
  changed is then put on the screen in one go (`show`). The rink's two copies have a width of their own, `wide`.
- **Keys.** Nugget on the Lisa has no keyboard events, only typed letters. But the console says which Shift-like keys are
  held, eight at most. So while a game is in play, `hold_keys` makes the game's keys eight of those in the console's own
  key tables, and puts them back for every pause, for any window in front, and however the game ends. The order it
  changes the tables in matters: `tests/test_lisa.c` checks that no letter can become Option-W, which closes the window.
- **Memory.** A game can have about 160 KB, and is stopped without a word if it asks for too much. So everything is
  asked for before the menu shows, and `plat_mem` says no while 16 KB is still free.

## What a 68000 is like

- **It stops dead on a word read or written at an odd address.** Modern compilers join byte writes into words,
  which is why `fixed.h` turns `store-merging` off. `tools/sim` catches it if it happens again.
- **Divide costs about 140 cycles and multiply up to 70**, out of 130,000 in a screen refresh. A 32-bit multiply
  or divide is a call to a library. Use tables and shifts in anything that runs every frame.
- **Memory is shared with the screen.** While the picture is being drawn the processor waits for its turn at each
  read and write, so touching memory less often matters more than using fewer instructions.
- **Nugget Linux takes its share**: between 30 and 40% of the processor, by our measurements.
- An `int` is 32 bits, but the processor works 16 at a time. Use `i16` where the numbers fit.

## Measuring speed

| With | What it is | What it's good for |
| --- | --- | --- |
| [tools/sim](../tools/sim/README.md) | The game alone on a simulated 68000 | Quick before and after comparisons |
| [tools/plus](../tools/plus/README.md) | Nugget Linux and the game on our own small Mac Plus | Testing on Nugget, installing, and where the time goes |
| [tools/snow](../tools/snow/README.md) | The same on Snow's Mac Plus, SE, Classic and Lisa | The closest we have to a real one's speed |
| T in the game's menu | Half a minute of each game, always the same, and the pictures a second it showed | Comparing any two machines, real ones too |
| A real Mac | [Issue 9](https://github.com/Shackelford-Creative/bit-rink-nugget/issues/9) | The truth |
