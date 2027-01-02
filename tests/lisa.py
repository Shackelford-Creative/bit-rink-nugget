#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""lisa.py DISK.image [OUTDIR]: the game on Nugget Linux for the Lisa, itself.

DISK.image is Nugget's hard disk for the Lisa with the game on it (tools/lisa/add.py). Starts it on
an emulated Lisa 2/10 (build/snowplus: tools/snow), and opens the ProFile, its Games folder and the
game. Runs the speed test, which also says how much memory is left; plays 2 on 2, 1 on 1 and a whole
shootout with made-up keys, held and tapped; pauses; has a menu over the window; and quits to the
desktop and starts it again. Then it starts the Lisa again from the disk as it was left: the record's
on it. And without the pictures' file, the game says what's missing. OUTDIR keeps the screens.
"""
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(TOP, 'tools', 'lisa'))
import add  # noqa: E402

SNOW = os.environ.get('SNOW') or os.path.join(TOP, 'build', 'snowplus')
GAME = subprocess.run([os.path.join(TOP, 'tools', 'game.sh'), 'GAME'], capture_output=True, text=True, check=True).stdout.strip()
# PLAN.md's: pictures a second, and KB of memory to leave free
LEAST = {'2 ON 2': 15, '1 ON 1': 15}
FREE = 24
WIDE, TALL = 720, 364		# the Lisa's screen
LEFT, TOP_ROW = 96, 88		# where the window is on it
# the desktop's there at 65 seconds: the ProFile, its Games folder, the game, which is up by 100
FOLDER = ['68 move 676 160', '71 dbl', '76 move 150 70', '78 dbl']
bad = 0


def check(ok, what):
    """a line for each thing that should be so; bad counts those that are not"""
    global bad
    print('ok  ' if ok else 'FAIL', what, flush=True)
    bad += not ok


class Lisa:
    """one run: the script's lines, done for secs seconds, and its screens"""

    def __init__(self, image, lines, secs, out, keep=None):
        os.makedirs(out, exist_ok=True)
        self.out = out
        script = os.path.join(out, 'script.txt')
        with open(script, 'w') as f:
            f.write('\n'.join(lines) + '\n')
        p = subprocess.run([SNOW, image, str(secs), '-s', script, '-o', out, '-e', '60', '-f', '60', *(['-w', keep] if keep else [])],
                           capture_output=True, text=True, errors='replace', env={**os.environ, 'MODEL': 'Lisa'})
        self.said = p.stdout + p.stderr
        with open(os.path.join(out, 'log.txt'), 'w') as f:
            f.write(self.said)
        if p.returncode:
            sys.exit(self.said)

    def screen(self, secs):
        """its bytes at that second, 1 black"""
        with open(os.path.join(self.out, f'f{round(secs * 60.294 / 60) * 60:06d}.pbm'), 'rb') as f:
            return f.read()[-WIDE // 8 * TALL:]

    def shows(self, secs):
        """'game' (the crowd along the window's left edge is mostly black) or 'desktop'"""
        bits = self.screen(secs)
        n = sum(bits[y * 90 + LEFT // 8].bit_count() for y in range(TOP_ROW + 4, TOP_ROW + 224))
        return 'game' if n > 220 * 8 * .6 else 'desktop'

    def line(self, secs, row, size=1):
        """the words in the middle of the window on one of the Mac's rows (src/screens.c), white on black"""
        bits, y = self.screen(secs), TOP_ROW + row * 2 // 3
        lit = [[not bits[(y + r * size) * 90 + x // 8] >> (7 - x % 8) & 1 for x in range(WIDE)] for r in range(5)]
        x0, x1 = LEFT + 104, LEFT + 408
        ink = [x for x in range(x0, x1) if any(r[x] for r in lit)]
        best = ''
        for start in range(ink[0] - 4 * size, ink[0] + 1) if ink else ():
            words = ''
            for x in range(start, ink[-1] + 1, 6 * size):
                glyph = tuple(sum(lit[r][x + c * size] << (7 - c) for c in range(5)) for r in range(5))
                words += FONT.get(glyph, '?')
            if words.count('?') < best.count('?') or not best:
                best = words
        return best


def font():
    """{the five bytes: the letter}, from src/font.h's Lisa letters"""
    with open(os.path.join(TOP, 'src', 'font.h')) as f:
        text = f.read().split('#else')[1]
    b = [int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', text)]
    return {tuple(b[i * 5:i * 5 + 5]): chr(32 + i) for i in reversed(range(len(b) // 5)) if i == 0 or any(b[i * 5:i * 5 + 5])}


FONT = font()


def play(t, end):
    """made-up keys: skating about, tapping and holding Space"""
    dice = random.Random(3)
    while t < end:
        held = dice.uniform(.2, .9)
        yield f'{t:.2f} key {dice.choice("wwads")} {held:.2f}'
        if dice.random() < .6:
            yield f'{t + .1:.2f} key SPACE {dice.choice([.1, .5])}'
        if dice.random() < .25:
            yield f'{t + .2:.2f} key {dice.choice("xc")} .15'
        t += held + .15


def main():
    """every run at once, as many as there are processors; and then the one from the disk they left"""
    disk = sys.argv[1]
    top = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()
    os.makedirs(top, exist_ok=True)
    disks = tempfile.mkdtemp()		# (Nugget's own, with what's been done to them: not for OUTDIR, which GitHub keeps)
    with open(disk, 'rb') as f:
        image = f.read()
    # (a disk with this game alone in Games has its icon in the first place)
    alone = add.Disk(image)
    for name in alone.names('Games'):
        if not name.startswith(GAME):
            alone.remove('Games:' + name)
    bare = add.Disk(alone.whole())
    bare.remove(f'Games:{GAME} Art')
    for d, name in (alone, 'alone.image'), (bare, 'bare.image'):
        with open(os.path.join(disks, name), 'wb') as f:
            f.write(d.whole())
    mine, bare = os.path.join(disks, 'alone.image'), os.path.join(disks, 'bare.image')
    opening = [*FOLDER, '84 move 82 94', '86 dbl']
    kept = os.path.join(disks, 'kept.image')

    def at(name):
        return os.path.join(top, name)
    jobs = {
        'speed': lambda: Lisa(mine, [*opening, '105 key t .2'], 185, at('speed')),
        'two': lambda: Lisa(mine, [*opening, '105 key s .1', '106 key s .1', '107 key s .1', '108 key d .1', '109 key d .1', '110 key SPACE .1',
                                   *play(113, 153), '155 key d 4', '156.5 key p .15', '162 key p .15', '164 key a 3', '165.5 key q .15',
                                   '172 key q .15', '180 dbl', '200 key s .1', '201 key s .1', '202 key a .1', '203 key SPACE .1',
                                   *play(206, 230), '231 key q .15', '236 key q .15'], 242, at('two')),
        'over': lambda: Lisa(mine, [*opening, '105 key SPACE .1', *play(108, 118), '120 move 126 12', '122 down', '122.2 up', '126 down', '126.2 up',
                                    '132 key p .15', *play(133, 142)], 144, at('over')),
        'bare': lambda: Lisa(bare, [*opening, '105 key SPACE .1'], 110, at('bare')),
        'shootout': lambda: shootout(mine, opening, at('shootout'), kept),
    }
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        ran = {name: job.result() for name, job in [(n, pool.submit(j)) for n, j in jobs.items()]}

    r = ran['speed']
    check(r.shows(66) == 'desktop' and r.shows(103) == 'game', 'the game opens from the ProFile')
    for row, game in (122, '2 ON 2'), (146, '1 ON 1'):
        said = r.line(183, row, 2)
        fps = re.fullmatch(game + r': ([\d.]+)', said)
        check(fps and float(fps[1]) >= LEAST[game], f'the speed test says "{said}" pictures a second')
    said = r.line(183, 184)
    free = re.match(r'(\d+) KB', said)
    check(free and int(free[1]) >= FREE, f'and "{said}"')

    r = ran['two']
    check(r.shows(153) == 'game', '2 on 2 on Legend, still on')
    check(r.screen(159) == r.screen(161), 'P pauses while a direction is held')
    check(r.screen(161) != r.screen(164), 'and P goes on')
    check(r.line(170, 277) == 'SPACE TO PLAY', 'Q, with a direction held, goes to the menu')
    check(r.shows(178) == 'desktop', 'and Q again to the desktop')
    check(r.shows(198) == 'game', 'started again')
    check(r.screen(215) != r.screen(220), '1 on 1, picked with the letters as they are typed')
    check(r.shows(241) == 'desktop', 'and back once more')

    r = ran['over']
    check(r.screen(128) == r.screen(131) and r.shows(131) == 'game', "a menu over it: it's drawn again, and waits")
    check(r.screen(135) != r.screen(140), 'till P')

    r = ran['bare']
    check(r.shows(100) == 'desktop' and r.screen(100) != r.screen(82), "without the pictures, a window says so")

    r, up = ran['shootout']
    check(up, f'a whole shootout, and its box score: "{r.line(up + 2, 283) if up else ""}"')
    if up:
        check(r.line(up + 2, 299) == 'SPACE: PLAY AGAIN    M: MENU', 'and what to press')
        with open(kept, 'rb') as f:
            left = add.Disk(f.read())
        record = left.get('NugPrefs:' + GAME) or b''
        check(record[:4] == b'BRK1' and len(record) == 34 and sum(record[27:31]) > 0, f'the record is on the disk: {record.hex()}')
        r = Lisa(kept, [*opening, '105 key s .1', '106 key d .1', '107 key SPACE .1', '112 key q .15'], 118, at('again'))
        got = r.screen(104)
        # (the picked game's box is white: the shootout's, the right-hand one)
        white = sum(8 - got[(TOP_ROW + 202 * 2 // 3) * 90 + (LEFT + x) // 8].bit_count() for x in range(312, 392, 8))
        check(white > 60, 'started again from that disk: the shootout is still picked')
    shutil.rmtree(disks)
    sys.exit(1 if bad else 0)


def box(r, secs):
    """the box score is up"""
    return 'PLAY AGAIN' in r.line(secs, 299)


def shootout(image, opening, out, kept):
    """a whole shootout, and the disk as it's left. How long one takes is up to its dice, and a tap of Space
    on the box score starts the next: so the made-up keys first play on, to see when a box score is up.
    The same keys always play the same game, and the second time they stop there. Says which second"""
    first = [*opening, '105 key s .1', '106 key s .1', '107 key d .1', '108 key SPACE .1']
    keys = list(play(111, 241))
    look = Lisa(image, [*first, *keys], 243, out + '-look')
    for s in range(130, 241):
        if box(look, s):
            r = Lisa(image, [*first, *(k for k in keys if float(k.split()[0]) < s)], s + 20, out, kept)
            if box(r, s + 2):
                return r, s
    return look, 0


if __name__ == '__main__':
    main()
