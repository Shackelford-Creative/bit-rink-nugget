# Building Nugget Linux, and the game's floppy

| Script | What it does |
| --- | --- |
| `build.sh DIR` | Gets Nugget Linux, its kernel and its desktop at fixed versions, and builds them in DIR: a compiler and C library for apps, Nugget's own SDK, and `image.bin`, which the emulators here start, and `lisa.image`, the Lisa's hard disk. About an hour and 15 GB |
| `app.sh DIR` | Builds the game with that, and puts it on an 800K floppy: `build/Bit Rink`, `build/bit-rink.dsk` and `build/bit-rink.image`. Then the Lisa's: `build/bit-rink-lisa.zip` to give out, and `build/lisa/disk.image`, Nugget's disk with the game on, to test. About a minute. `room.py` gives the floppy room to save on, which Nugget's own `sdk/mkdisk.py` doesn't |
| `pins.sh` | The versions of Nugget Linux, Linux, BusyBox and the rest that are built |
| `sources.sh OUT.tar` | Packs the source of everything on the floppy, for a release |

Both need Docker, and `app.sh` needs Python's `machfs` too. GitHub Actions runs them on every push and keeps the
floppy with the run (`.github/workflows/nugget.yml`); what `build.sh` makes is kept between runs until the script
changes.

To move to a newer Nugget Linux, change the versions at the top of `build.sh` and run `tests/nugget.py` and `tests/lisa.py`.
