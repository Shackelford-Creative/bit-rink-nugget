#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""nugget.py IMAGE.bin DISK.dsk [OUTDIR]: the game on Nugget Linux itself.

Starts Nugget's desktop in the Macintosh Plus stand-in (tools/plus), opens the floppy, its
Games folder and the game, plays 2 on 2 on each level, 1 on 1 on the hardest and a shootout
for a minute and a half each, quits to the desktop, and starts and quits it again. Then it
drags the game to a hard disk, starts again with no floppy and opens it from the Apps menu.
Last, a whole shootout: the box score comes up, and the record is on the hard disk and read
again the next time. It fails if the game or the desktop isn't on the screen when it should
be, or if play averages under LEAST frames a second. OUTDIR keeps the screens.

MAC=build/snowplus plays it on Snow's Macintosh Plus instead, and with MODEL=SE or
MODEL=Classic on that one. Snow has no way to start from the hard disk, but its floppy can be
unlocked: there the whole shootout's record is kept on that.
"""
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools', 'plus'))
import mkhd

# frames a second, by skaters a side (0: a shootout). PLAN.md's goal is 30; 2 on 2 is at 28 to 30
# so far, so this only keeps it from getting slower. One game differs from the next by up to 1.4 (six of the
# same build: 26.7 to 28.1, averaging 27.4), so 2 on 2's three games also have an average to keep
LEAST = {0: 30, 1: 30, 2: 26}
AVERAGE = 27
MAC = os.environ.get('MAC') or os.path.join(os.path.dirname(__file__), '..', 'build', 'plus')
GAME = subprocess.run([os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'game.sh'), 'GAME'], capture_output=True, text=True, check=True).stdout.strip()
SNOW = 'snowplus' in MAC
if SNOW:  # (it counts only pictures that differ, and is a little slower)
    AVERAGE = 20
    # (a shootout stands still between tries. Legend, the slowest 2 on 2, ran at 19.9 to 21.2 in nine games)
    LEAST = {0: 0, 1: 30, 2: 19}
# (the desktop's there at about 50 seconds: the kernel looks for SCSI devices first)
OPEN = ['60 move 467 158', '60.5 dbl', '68 move 66 68', '68.5 dbl', '76 move 82 88', '76.5 dbl']


def play(t, end):
    """made-up keys: skating about, tapping and holding Space"""
    dice = random.Random(3)
    while t < end:
        held = dice.uniform(.2, .9)
        yield f'{t:.2f} key {dice.choice(["UP", "UP", "LEFT", "RIGHT", "DOWN"])} {held:.2f}'
        if dice.random() < .6:
            yield f'{t + .1:.2f} key SPACE {dice.choice([.08, .5])}'
        if dice.random() < .25:
            yield f'{t + .2:.2f} key {dice.choice("XC")} .1'
        t += held + .15


def run(image, disk, lines, secs, out, hard=None, floppy=None):
    """a Mac of its own, doing the script's lines for secs seconds; its screens and what it said go
    to out"""
    os.makedirs(out, exist_ok=True)
    script = os.path.join(out, 'script.txt')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    # (floppy: one that isn't locked, which only Snow has)
    disks = (['-d', disk] if disk else []) + (['-h', hard] if hard else []) + (['-w', floppy] if floppy else [])
    p = subprocess.run([MAC, image, str(secs), '-s', script, '-o', out, '-e', '60', '-f', '45', *disks],
                       capture_output=True, text=True, errors='replace')
    with open(os.path.join(out, 'log.txt'), 'w') as f:
        f.write(p.stdout + p.stderr)
    if p.returncode:
        sys.exit(p.stdout + p.stderr)
    return p.stdout + p.stderr


def shows(out, secs):
    """'desktop' (its menu bar's white), 'game' (its crowd's mostly black) or '?'"""
    with open(os.path.join(out, f'f{round(secs * 60.15 / 60) * 60:06d}.pbm'), 'rb') as f:
        bits = f.read()[-64 * 342:]
    black = sum(b.bit_count() for b in bits[:64 * 18]) / (512 * 18)
    return 'desktop' if black < .1 else 'game' if black > .6 else '?'


def white(out, secs, x0, y0, x1, y1):
    """nothing black in that part of the screen, at that second"""
    with open(os.path.join(out, f'f{round(secs * 60.15 / 60) * 60:06d}.pbm'), 'rb') as f:
        bits = f.read()[-64 * 342:]
    return not any(bits[y * 64 + x // 8] >> (7 - x % 8) & 1 for y in range(y0, y1) for x in range(x0, x1))


def box_up(out, secs):
    """the box score's panel: its frame's white line, and black inside it"""
    return white(out, secs, 60, 30, 61, 310) and not white(out, secs, 62, 30, 63, 310)


bad = 0


def check(ok, what):
    """a line for each thing that should be so; bad counts those that are not"""
    global bad
    print('ok  ' if ok else 'FAIL', what, flush=True)
    bad += not ok


def shootout(image, opening, t, then, out, hard=None, floppy=None):
    """a whole shootout that starts at second t, and the lines to do once its box score is up, in
    seconds from there. Says which second that was.

    How long a shootout takes is up to its dice, and a tap of Space on the box score starts the
    next one. So the made-up keys first play on for two minutes, to see when a box score is up.
    The same keys always play the same game: the second time they stop right there."""
    kept = hard or floppy
    if kept:
        shutil.copyfile(kept, kept + '.before')
    keys = list(play(t, t + 130))
    look = out + '-look'
    run(image, None, [*opening, *keys], t + 130, look, hard, floppy)
    for s in range(t + 20, t + 130):
        if box_up(look, s):
            if kept:
                shutil.copyfile(kept + '.before', kept)
            lines = [x for x in keys if float(x.split()[0]) < s]
            for x in then:
                after, what = x.split(' ', 1)
                lines.append(f'{s + float(after):g} {what}')
            run(image, None, [*opening, *lines], s + 26, out, hard, floppy)
            if box_up(out, s + 1):  # (if not, a Space was on its way just then)
                return s
    check(False, 'a shootout ends within two minutes')
    sys.exit(1)


def unlocked(image, disk, out):
    """a floppy that isn't locked, and no hard disk: the record and the picks are kept on it"""
    os.makedirs(out, exist_ok=True)
    mine = os.path.join(out, 'mine.dsk')
    shutil.copyfile(disk, mine)
    shootout(image, [*OPEN, '94 key DOWN .1', '95 key DOWN .1', '96 key RIGHT .1', '97 key SPACE .1'], 101,
             ['2 key M .1', '8 key Q .1'], out, floppy=mine)
    with open(mine, 'rb') as f:
        kept = mkhd.volume(f.read()).get('NugPrefs:' + GAME) or b''
    check(kept[:4] == b'BRK1' and len(kept) == 34 and sum(kept[27:31]) > 0, f'the record is on the floppy: {kept.hex()}')
    run(image, None, OPEN, 96, out + '-again', floppy=mine)
    check(white(out + '-again', 94, 292, 202, 398, 205), 'the shootout is still picked the next time')


def main():
    """five games at once for their speed, then quitting, and then the install and a whole shootout"""
    image, disk = sys.argv[1:3]
    top = sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()
    games = []
    for side, level in ((2, 0), (2, 1), (2, 2), (1, 2), (0, 1)):
        name = f'{f"{side} on {side}" if side else "Shootout"}, {("Rookie", "Pro", "Legend")[level]}'
        out = os.path.join(top, name.lower().replace(', ', '-').replace(' ', '-'))
        # (the menu starts on your team, with 2 on 2 and Rookie picked)
        picks = ['DOWN'] * 2 + ['LEFT'] * (side == 1) + ['RIGHT'] * (side == 0) + ['DOWN'] + ['RIGHT'] * level
        t = 94 + len(picks)
        lines = OPEN + [f'{94 + i} key {k} .1' for i, k in enumerate(picks)]
        lines += [f'{t} key SPACE .1', f'{t + 4} mark PLAY', *play(t + 4, t + 94), f'{t + 95} mark AFTER']
        games.append((side, name, out, t, lines))
    # (each on a Mac of its own, as many at once as there are processors)
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        said = list(pool.map(lambda g: run(image, disk, g[4], g[3] + 96, g[2]), games))
    twos = []
    for (side, name, out, t, _), said in zip(games, said):
        check(shows(out, 58) == 'desktop', f'{name}: the desktop starts')
        check(shows(out, 92) == 'game', f'{name}: the game opens from the floppy')
        check(shows(out, t + 90) == 'game', f'{name}: still playing after a period')
        fps = re.search(r'PLAY: ([\d.]+) frames a second.*', said)
        if fps and side == 2:
            twos.append(float(fps[1]))
        check(fps and float(fps[1]) >= LEAST[side], f'{name}: {fps[0] if fps else "no frame rate"}')
    mean = sum(twos) / len(twos)
    check(len(twos) == 3 and mean >= AVERAGE, f'2 on 2 averages {mean:.1f} frames a second')
    out = os.path.join(top, 'quit')
    run(image, disk, OPEN + ['94 key SPACE .1', '102 key P .1', '104 key P .1', '106 key Q .1', '109 key Q .1',
                             '118 dbl', '136 key Q .1'], 146, out)
    check(shows(out, 104) == 'game', 'a game, before quitting')
    check(shows(out, 116) == 'desktop', 'Q twice: back to the desktop')
    check(shows(out, 134) == 'game', 'started again')
    check(shows(out, 144) == 'desktop', 'and back once more')

    if SNOW:
        unlocked(image, disk, os.path.join(top, 'unlocked'))
        sys.exit(1 if bad else 0)
    # the floppy's Games, and Nugget HD's window moved below it; the game dragged to its Games folder
    hard = os.path.join(top, 'hard.hda')
    mkhd.make(image, hard)
    run(image, disk, ['60 move 467 158', '60.5 dbl', '70 move 66 68', '70.5 dbl', '80 move 467 218', '80.5 dbl',
                      '92 move 310 76', '92.4 down', '92.8 move 300 150', '93.2 move 290 216', '93.8 up',
                      '98 move 82 88', '98.5 down', '99 move 110 120', '99.4 move 140 200', '99.8 move 170 237',
                      '101 up'], 125, os.path.join(top, 'install'), hard)
    with open(disk, 'rb') as f:
        floppy = mkhd.volume(f.read())
    check(mkhd.files(hard).get('Games:' + GAME) == floppy['Games:' + GAME], 'dragged to the hard disk')
    out = os.path.join(top, 'installed')
    run(image, None, ['60 move 52 9', '60.5 down', '61.5 move 70 43', '62.5 move 120 44', '63.5 move 170 44', '66 up',
                      '84 key SPACE .1', '92 key P .1', '94 key P .1', '96 key Q .1', '99 key Q .1'], 110, out, hard)
    check(shows(out, 58) == 'desktop', 'started again with no floppy')
    check(shows(out, 82) == 'game', 'opened from the Apps menu')
    check(shows(out, 94) == 'game', 'a game, from the hard disk')
    check(shows(out, 106) == 'desktop', 'and back to the desktop')
    # a whole shootout: its box score, the record on the disk, and what was picked there again the next time
    apps = ['60 move 52 9', '60.5 down', '61.5 move 70 43', '62.5 move 120 44', '63.5 move 170 44', '66 up']
    out = os.path.join(top, 'shootout-end')
    up = shootout(image, [*apps, '84 key DOWN .1', '85 key DOWN .1', '86 key RIGHT .1', '87 key SPACE .1'], 91,
                  ['2 key M .1', '12 key Q .1'], out, hard)
    check(box_up(out, up + 1), 'the box score after a shootout')
    check(shows(out, up + 24) == 'desktop', 'M and Q: back to the desktop')
    kept = mkhd.files(hard).get('NugPrefs:' + GAME, b'')
    won, lost = (int.from_bytes(kept[i:i + 2], 'big') for i in (27, 29))
    check(kept[:4] == b'BRK1' and len(kept) == 34 and won + lost > 0, f'the record is on the hard disk: {kept.hex()}')
    out = os.path.join(top, 'again')
    run(image, None, apps, 90, out, hard)
    check(white(out, 88, 292, 202, 398, 205), 'the shootout is still picked the next time')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
