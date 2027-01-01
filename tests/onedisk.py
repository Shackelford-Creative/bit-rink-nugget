#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""onedisk.py DISK.dsk [OUTDIR]: the disk that starts straight into the game.

The Macintosh Plus stand-in (tools/plus) starts from it, by the disk's own
loader. The game has to be up within MENU seconds with nothing touched, play a
period of 2 on 2, quit to the desktop, and open again from the Apps menu. Then
it plays a whole shootout, to the box score and back to the menu.
"""
import os
import re
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

import nugget
from nugget import GAME, check, play, run, shows

MENU = 138
# the game's place in the Apps menu, which is by the alphabet
ROW = 28 + 16 * sorted([GAME, 'Eyes', 'NugMon', 'NugTerm'], key=str.lower).index(GAME)


def main():
    """two Macs started from the disk: one plays a period and quits, one a whole shootout"""
    disk = sys.argv[1]
    top = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()
    out = os.path.join(top, 'one-disk')
    t = MENU + 2
    end = os.path.join(top, 'one-disk-end')
    with ThreadPoolExecutor(2) as pool:
        other = pool.submit(run, disk, None, [
            *(f'{t - 3 + i} key {k} .1' for i, k in enumerate(['DOWN', 'DOWN', 'RIGHT'])), f'{t + 1} key SPACE .1',
            *play(t + 5, t + 79), f'{t + 150} key M .1'], t + 160, end)
        said = pool.submit(run, disk, None, [*(f'{t - 3 + i} key {k} .1' for i, k in enumerate(['DOWN', 'DOWN', 'DOWN', 'RIGHT'])), f'{t + 1} key SPACE .1', f'{t + 5} mark PLAY', *play(t + 5, t + 65),
                            f'{t + 66} mark AFTER', f'{t + 70} key Q .1', f'{t + 74} key Q .1',
                            f'{t + 84} move 52 9', f'{t + 85} down', f'{t + 87} move 70 {ROW}', f'{t + 89} up',
                            f'{t + 108} key SPACE .1', f'{t + 118} key Q .1', f'{t + 122} key Q .1'], t + 134, out).result()
        other.result()
    check('called the ROM' not in said, 'the loader asks the ROM for nothing unexpected')
    check(shows(out, MENU) == 'game', f'starts into the game within {MENU} seconds')
    check(shows(out, t + 64) == 'game', 'still playing after a period')
    fps = re.search(r'PLAY: ([\d.]+) frames a second.*', said)
    check(fps and float(fps[1]) >= nugget.LEAST[2], fps[0] if fps else 'no frame rate')
    check(shows(out, t + 83) == 'desktop', 'Q twice: to the desktop')
    check(shows(out, t + 106) == 'game', 'opened again from the Apps menu')
    check(shows(out, t + 116) == 'game', 'a game')
    check(shows(out, t + 132) == 'desktop', 'and back to the desktop')
    check(nugget.box_up(end, t + 148), 'a whole shootout, to its box score')
    check(nugget.white(end, t + 158, 292, 202, 398, 205), 'and M to the menu, with no disk to save the record on')
    sys.exit(1 if nugget.bad else 0)


if __name__ == '__main__':
    main()
