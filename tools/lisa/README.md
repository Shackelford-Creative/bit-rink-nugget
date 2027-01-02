# Putting the game on a Lisa's disk

    python3 tools/lisa/add.py nugget-lisa.image

`add.py` puts what is in the `Games` folder beside it into the Games folder of a Nugget Linux hard disk for the Lisa,
and writes a new disk image. It needs only Python 3, and only reads the old image. In a release, that script, the
game's two files and `README.txt` are one zip, which `tools/nugget/app.sh` makes. (Here there is no `Games` folder:
after a build, use the copy in `build/lisa/`.)

Nugget Linux for the Lisa has no way to read a file from another disk, so the game has to be on the hard disk image
before the Lisa starts from it. Nugget's `lisa/mklisa.py` can only make a whole new disk. This changes one that is
in use, and keeps the files and the saved record on it. `lisa/pfs.c` in Nugget describes the disk's filesystem.

`tests/test_add.py` tests it on made-up disks, and `tests/lisa.py` plays the game from a real one.
