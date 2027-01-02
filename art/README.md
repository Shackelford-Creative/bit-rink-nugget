# Bit Rink's name and art

**The pictures are copyright Shackelford Creative, LLC, all rights reserved except what
[NAME-AND-LOOK.md](../NAME-AND-LOOK.md) allows. The GPL does not cover them. "Bit Rink" is our trademark.**

Delete this folder and the same game builds as Nugget Hockey, which is all open source: [FORKING.md](../FORKING.md).

| File | What it is |
| --- | --- |
| `mkart.py` | Draws the players, goalies and the small pictures, and writes `bit-rink.art` |
| `crests.txt` | The fourteen teams' crests, a character a pixel |
| `bit-rink.art` | The pictures as the game reads them. Made by `mkart.py`: change that or `crests.txt`, not this |
| `bit-rink-lisa.art` | The same for the Lisa, with two rows for every three. Made with it |
| `game.h` | The game's name and its teams' names. The code in it is GPL, as it's compiled in; the name is a trademark |

After a change, run `python3 art/mkart.py`. With `--preview FILE.pgm` it also makes a picture of the players.

You may share these unchanged with the game, and change them in your own copy. You may not release a changed version
of the game with them.

No picture is compiled into the program. The build puts `bit-rink.art` after it (`tools/nugget/add-art.py`), and the
game reads it at the start. The Lisa's stays a file of its own beside the game.
