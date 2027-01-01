#!/usr/bin/env python3
"""nugget.py IMAGE.bin DISK.dsk [OUTDIR]: the game on Nugget Linux itself.

Starts Nugget's desktop in the Macintosh Plus stand-in (tools/plus), opens the
floppy, its Games folder and Bit Rink, plays 2 on 2 on each level and 1 on 1 on
the hardest for a minute and a half, quits to
the desktop, and starts and quits it again. It fails if the game isn't on the
screen when it should be, if the desktop isn't back after, or if play averages
under LEAST frames a second. OUTDIR keeps the screens.
"""
import os
import random
import re
import subprocess
import sys
import tempfile

# frames a second, by skaters a side. PLAN.md's goal is 30; 2 on 2 is at 28 to 30
# so far, so this only keeps it from getting slower
LEAST = {1: 30, 2: 27}
OPEN = ['50 move 467 158', '50.5 dbl', '58 move 66 68', '58.5 dbl', '66 move 82 88', '66.5 dbl']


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


def run(image, disk, lines, secs, out):
    os.makedirs(out, exist_ok=True)
    script = os.path.join(out, 'script.txt')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    plus = os.path.join(os.path.dirname(__file__), '..', 'build', 'plus')
    p = subprocess.run([plus, image, str(secs), '-s', script, '-o', out, '-e', '60', '-f', '45', '-d', disk],
                       capture_output=True, text=True)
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


bad = 0


def check(ok, what):
    global bad
    print('ok  ' if ok else 'FAIL', what, flush=True)
    bad += not ok


def main():
    image, disk = sys.argv[1:3]
    top = sys.argv[3] if len(sys.argv) > 3 else tempfile.mkdtemp()
    for side, level in ((2, 0), (2, 1), (2, 2), (1, 2)):
        name = f'{side} on {side}, {("Rookie", "Pro", "Legend")[level]}'
        out = os.path.join(top, name.lower().replace(', ', '-').replace(' ', '-'))
        picks = ['UP'] * (side == 1) + ['RIGHT'] * level	# (the menu starts on 2 on 2, Rookie)
        t = 84 + len(picks)
        lines = OPEN + [f'{84 + i} key {k} .1' for i, k in enumerate(picks)]
        lines += [f'{t} key SPACE .1', f'{t + 4} mark PLAY', *play(t + 4, t + 94), f'{t + 95} mark AFTER']
        said = run(image, disk, lines, t + 96, out)
        check(shows(out, 48) == 'desktop', f'{name}: the desktop starts')
        check(shows(out, 82) == 'game', f'{name}: the game opens from the floppy')
        check(shows(out, t + 90) == 'game', f'{name}: still playing after a period')
        fps = re.search(r'PLAY: ([\d.]+) frames a second.*', said)
        check(fps and float(fps[1]) >= LEAST[side], f'{name}: {fps[0] if fps else "no frame rate"}')
    out = os.path.join(top, 'quit')
    run(image, disk, OPEN + ['84 key SPACE .1', '92 key P .1', '94 key P .1', '96 key Q .1', '99 key Q .1',
                             '108 dbl', '126 key Q .1'], 136, out)
    check(shows(out, 94) == 'game', 'a game, before quitting')
    check(shows(out, 106) == 'desktop', 'Q twice: back to the desktop')
    check(shows(out, 124) == 'game', 'started again')
    check(shows(out, 134) == 'desktop', 'and back once more')
    sys.exit(1 if bad else 0)


main()
