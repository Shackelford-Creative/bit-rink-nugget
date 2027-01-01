# The pictures

    python3 tools/art/mkart.py [--preview FILE.pgm]

writes two files:

- `art/bit-rink.art`: each pose of the skaters and goalies, in the solid and the outlined kit, and the fourteen
  teams' crests. It isn't part of the program: the build puts it at the end of the game's file
  (`tools/nugget/add-art.py`), and the game reads it at the start. `main()` in the script has its layout.
- `src/font.h`: the letters, from `font.txt`.

The players are Bit Rink's, drawn again by the script for a screen of black and white pixels: to change one, change
the script. The crests are in `art/crests.txt`, a character a pixel: change them there. `--preview` also makes a
picture of the players.

The pictures have terms of their own: [NAME-AND-LOOK.md](../../NAME-AND-LOOK.md).
