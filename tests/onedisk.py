#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""onedisk.py DISK.dsk [OUTDIR]: the disk that starts straight into the game.

The Macintosh Plus stand-in (tools/plus) starts from it, by the disk's own
loader. The game has to be up within MENU seconds with nothing touched, play a
period of 2 on 2, quit to the desktop, and open again from the Apps menu.
"""
import os
import re
import sys
import tempfile

import nugget
from nugget import check, play, run, shows

MENU = 138


def main():
    disk = sys.argv[1]
    top = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()
    out = os.path.join(top, 'one-disk')
    t = MENU + 2
    said = run(disk, None, [f'{t} key RIGHT .1', f'{t + 1} key SPACE .1', f'{t + 5} mark PLAY', *play(t + 5, t + 65),
                            f'{t + 66} mark AFTER', f'{t + 70} key Q .1', f'{t + 74} key Q .1',
                            f'{t + 84} move 52 9', f'{t + 85} down', f'{t + 87} move 70 28', f'{t + 89} up',
                            f'{t + 108} key SPACE .1', f'{t + 118} key Q .1', f'{t + 122} key Q .1'], t + 134, out)
    check('called the ROM' not in said, 'the loader asks the ROM for nothing unexpected')
    check(shows(out, MENU) == 'game', f'starts into the game within {MENU} seconds')
    check(shows(out, t + 64) == 'game', 'still playing after a period')
    fps = re.search(r'PLAY: ([\d.]+) frames a second.*', said)
    check(fps and float(fps[1]) >= nugget.LEAST[2], fps[0] if fps else 'no frame rate')
    check(shows(out, t + 83) == 'desktop', 'Q twice: to the desktop')
    check(shows(out, t + 106) == 'game', 'opened again from the Apps menu')
    check(shows(out, t + 116) == 'game', 'a game')
    check(shows(out, t + 132) == 'desktop', 'and back to the desktop')
    sys.exit(1 if nugget.bad else 0)


if __name__ == '__main__':
    main()
