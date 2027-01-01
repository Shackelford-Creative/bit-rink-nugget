# One disk that starts the game

A second way to get Bit Rink, beside the plain floppy: an 800K disk a Macintosh Plus, SE or Classic with 4 MB starts
from, which goes straight into the game. Nothing else is needed. It is Nugget Linux's single-disk system with the
game put in, and the shell tools the game doesn't need left out to make room. About 18 KB is left on the disk.

| File | What it does |
| --- | --- |
| `base.sh` | Makes the smaller system, inside Nugget's build container. `tools/nugget/build.sh` runs it |
| `busybox.frag` | Which shell tools are left out |
| `desktop.py`, `loader.py` | The disk's own name (from `tools/game.sh`), and opening the game at the start |
| `logo.txt` | Nugget Hockey's logo. Bit Rink's is `art/logo.txt` |
| `onedisk.sh DIR` | Puts the game in and writes `build/bit-rink-one-disk.dsk` and `.image` |

    tools/onedisk/onedisk.sh ~/nugget-kit/onedisk     # after tools/nugget/app.sh; needs genromfs, zopfli, machfs
    tests/onedisk.py build/bit-rink-one-disk.dsk SCREENS

The test starts [tools/plus](../plus/README.md) from the disk, by its own loader, and plays. The menu is up after
about two minutes there, most of it reading and unpacking. How fast a real drive reads is a guess in that.

- Q in the menu goes to the desktop, and Apps opens the game again.
- It can't copy the game to a hard disk. The plain floppy, with Nugget Linux's own disks, does that.
- Nugget Linux asks that a changed version goes by another name, so this disk calls itself Bit Rink, "on Nugget
  Linux", in its start-up screen and its About box.
