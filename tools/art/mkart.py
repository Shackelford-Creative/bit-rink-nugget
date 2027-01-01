#!/usr/bin/env python3
"""mkart.py: writes art/bit-rink.art, the players and crests as black and white
pictures, and src/font.h, the letters.

Copyright Shackelford Creative, LLC. The shapes drawn here are Bit Rink's art, which
isn't under the GPL: NAME-AND-LOOK.md has their terms.

The shapes are Bit Rink's own (SpriteForge in Sprites.swift, the standard look),
drawn again here at this screen's size in black, white and a dot pattern, rather
than shrunk from color pictures: a plain conversion turns to mush in one bit.

  mkart.py [--preview FILE.pgm]
"""
import math, os, struct, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
SX = SY = 1.5           # pixels to one of the standard look's (the Mac; the Lisa's are wider)
CLEAR, WHITE, BLACK, DOTS, LDOTS = range(5)

class Kit:
    """which ink each part is in: (base, in shadow)"""
    def __init__(s, **k): s.__dict__.update(k)

# one side solid, one in outline (PLAN.md: teams told apart without color)
SOLID = Kit(jersey=(BLACK, BLACK), trim=(WHITE, WHITE), helmet=(BLACK, BLACK), shine=WHITE,
            gloves=(WHITE, WHITE), pants=(DOTS, BLACK), pads=(WHITE, WHITE), padtrim=(BLACK, BLACK))
OUTLINE = Kit(jersey=(WHITE, WHITE), trim=(BLACK, BLACK), helmet=(WHITE, LDOTS), shine=WHITE,
              gloves=(BLACK, BLACK), pants=(DOTS, DOTS), pads=(WHITE, WHITE), padtrim=(BLACK, BLACK))
SKIN = (WHITE, WHITE); BOOT = (BLACK, BLACK); STEEL = (BLACK, BLACK); CAGE = (WHITE, LDOTS)

class Canvas:
    def __init__(s, w, h, mirror):
        s.uw, s.w, s.h, s.mirror = w, math.ceil(w * SX) + 2, math.ceil(h * SY) + 2, mirror
        s.p = [[CLEAR] * s.w for _ in range(s.h)]
    def X(s, x): return s.uw - x if s.mirror else x
    def set(s, i, j, c):
        if 0 <= i < s.w and 0 <= j < s.h: s.p[j][i] = c
    def ink(s, c, nx, ny):
        lit = -.6 * nx - .8 * ny
        return c[1] if lit < -.32 else c[0]
    def each(s, x0, y0, x1, y1):
        """the pixels whose middle is inside, with that middle in the standard look's units"""
        for j in range(s.h):
            for i in range(s.w):
                u, v = (i - .5) / SX, (j - .5) / SY
                if x0 <= u <= x1 and y0 <= v <= y1: yield i, j, u, v
    def blob(s, x, y, rx, ry, c, band=None, bc=None):
        x = s.X(x)
        for i, j, u, v in s.each(x - rx, y - ry, x + rx, y + ry):
            nx, ny = (u - x) / rx, (v - y) / ry
            if nx * nx + ny * ny <= 1: s.set(i, j, s.ink(bc if band and band(nx, ny) else c, nx, ny))
    def box(s, x0, y0, x1, y1, c, band=None, bc=None):
        a, b = sorted((s.X(x0), s.X(x1))); cx, cy, hw, hh = (a + b) / 2, (y0 + y1) / 2, (b - a) / 2, (y1 - y0) / 2
        for i, j, u, v in s.each(a, y0, b, y1):
            nx, ny = (u - cx) / hw, (v - cy) / hh
            if abs(nx) > .85 and abs(ny) > .85: continue
            s.set(i, j, s.ink(bc if band and band(nx, ny) else c, nx * 1.1, ny * .35))
    def dot(s, x, y, c): s.set(round(s.X(x) * SX + .5), round(y * SY + .5), c)
    def line(s, x0, y0, x1, y1, c):
        x0, x1 = s.X(x0), s.X(x1); n = int(max(abs(x1 - x0) * SX, abs(y1 - y0) * SY)) + 1
        for k in range(n + 1):
            t = k / n; s.set(round((x0 + (x1 - x0) * t) * SX + .5), round((y0 + (y1 - y0) * t) * SY + .5), c)
    def edge(s, c):
        """a line around everything"""
        e = [(i, j) for j in range(s.h) for i in range(s.w) if s.p[j][i] == CLEAR and any(
            0 <= i + a < s.w and 0 <= j + b < s.h and s.p[j + b][i + a] != CLEAR for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for i, j in e: s.p[j][i] = c

# the jersey numbers, 3 x 5 (Sprites.swift)
DIGITS = {'4': ('#.#', '#.#', '###', '..#', '..#'), '0': ('###', '#.#', '#.#', '#.#', '###')}

def number(c, text, x, y, ink):
    left = round(c.X(x) * SX) - (len(text) * 4 - 1) // 2
    for n, ch in enumerate(text):
        for r, row in enumerate(DIGITS[ch]):
            for k, b in enumerate(row):
                if b == '#': c.set(left + n * 4 + k, round(y * SY) + r, ink)

def skater(k, back, frame):
    c = Canvas(18, 28, not back)
    def stick():
        c.line(14.9, 13.5, 16.7, 24.8, BLACK)

        c.line(12.6, 25, 17.2, 25, BLACK); c.line(12.6, 25.7, 17, 25.7, BLACK)
    if back: stick()
    for lx, ly in (((6.5, 0), (11.5, 0)) if not frame else ((5.8, -1), (12.2, .5))):
        c.box(lx - 1.9, 23.6 + ly, lx + 1.9, 25.4 + ly, BOOT)
        c.line(lx - 2.3, 26 + ly, lx + 2.3, 26 + ly, BLACK)
        c.box(lx - 1.7, 18.5 + ly, lx + 1.7, 23.8 + ly, k.jersey, lambda _, n: -.1 < n < .35, k.trim)
    c.box(4.2, 15, 13.8, 19.6, k.pants)
    for x in (3.3, 14.7): c.blob(x, 11.4, 1.9, 3.5, k.jersey, lambda _, n: .15 < n < .55, k.trim)
    c.blob(9, 11, 6.1, 5.4, k.jersey, lambda _, n: .5 < n < .78, k.trim)
    # (the arms apart from the body: a line, where the color look has shading)
    for x in (4.4, 13.6): c.line(x, 9.6, x, 13.6, k.trim[0])
    if back: number(c, '40', 9, 9.2, k.trim[0])
    c.blob(3.4, 15.2, 1.7, 1.7, k.gloves); c.blob(14.6, 14.6, 1.8, 1.8, k.gloves)
    c.blob(9, 4.6, 4.3, 4.3, (BLACK, BLACK)); c.blob(9, 4.6, 3.7, 3.7, k.helmet)
    if back:
        c.line(7, 3.4, 7.8, 2.4, k.shine)
    else:
        c.box(6.4, 4.6, 11.6, 7.6, SKIN); c.line(6.2, 4.3, 11.8, 4.3, BLACK)
        c.dot(8, 5.7, BLACK); c.dot(10, 5.7, BLACK)
        stick()
    c.edge(BLACK); c.edge(WHITE)
    return c, (c.X(9), 25)

def goalie(k, back):
    c = Canvas(24, 26, not back)
    band = lambda _, n: -.45 < n < -.2 or .35 < n < .55
    for x0 in (4.6, 13.4):
        c.box(x0 - .6, 14, x0 + 6.6, 25.6, BOOT)
        c.box(x0, 14.5, x0 + 6, 24.4, k.pads, band, k.padtrim)
    c.box(6.4, 12.5, 17.6, 16.4, k.pants)
    c.blob(12, 9.8, 7, 5.2, k.jersey, lambda _, n: .5 < n < .78, k.trim)
    c.blob(3.6, 12, 3.1, 3.2, k.gloves)
    c.box(17.8, 8, 23, 15.2, BOOT); c.box(18.4, 8.6, 22.4, 14.6, (WHITE, WHITE), lambda _, n: n > .45, k.padtrim)
    c.blob(12, 4.4, 4.5, 4.5, (BLACK, BLACK)); c.blob(12, 4.4, 3.9, 3.9, k.helmet)
    if back:
        c.line(10, 3.2, 10.8, 2.2, k.shine)
    else:
        c.box(9.4, 3.4, 14.6, 7.4, CAGE)
        for x in (10.6, 12, 13.4): c.line(x, 3.6, x, 7, BLACK)
        c.line(19.5, 14.6, 14.5, 23.2, BLACK); c.box(7.5, 23.4, 15.5, 24.8, BOOT)
    c.edge(BLACK); c.edge(WHITE)
    return c, (c.X(12), 23)

def puck():
    c = Canvas(8, 6, False)
    c.blob(4, 3, 2.9, 2, (BLACK, BLACK)); c.dot(3, 2, WHITE); c.edge(WHITE)
    return c, (4, 3)

def arrow():
    """over your head in 2-on-2"""
    c = Canvas(11, 8, False)
    for r in range(6):
        for i in range(r, 11 - r): c.set(2 + i, 1 + r, BLACK)
    c.edge(WHITE)
    return c, (5, 5)

def broken(c, x, y, flip):
    """a stick in two: the shaft, and the blade a little way off"""
    a = -1 if flip else 1
    for k in range(11):
        for t in (0, 1): c.set(x + k, y + (k * a) // 2 + t, BLACK)
    for k in range(5):
        for t in (0, 1): c.set(x + 14 + k, y + 2 * a + (k * a) // 2 + t, BLACK)
    for k in range(5): c.set(x + 19 + k, y + 4 * a, BLACK); c.set(x + 19 + k, y + 4 * a + 1, BLACK)

def pieces():
    """a broken stick on the ice"""
    c = Canvas(18, 7, False)
    broken(c, 2, 2, False)
    c.edge(WHITE)
    return c, (8, 3)

def bare():
    """the bubble over whoever's playing without one"""
    c = Canvas(22, 12, False)
    for y in range(1, 13):
        for x in range(1, 31): c.set(x, y, BLACK if y in (1, 12) or x in (1, 30) else WHITE)
    for r in range(3):
        for x in range(13 + r, 18 - r): c.set(x, 13 + r, BLACK)
    broken(c, 4, 4, False)
    c.edge(WHITE)
    return c, (10, 10.6)

def hey(font):
    """the bubble in its place, while you call for the puck"""
    c = Canvas(20, 12, False)
    for y in range(1, 12):
        for x in range(1, 28): c.set(x, y, BLACK if y in (1, 11) or x in (1, 27) else WHITE)
    for r in range(3):
        for x in range(12 + r, 17 - r): c.set(x, 12 + r, BLACK)
    for n, ch in enumerate('HEY!'):
        for r, row in enumerate(font[ch]):
            for k, b in enumerate(row):
                if b == '#': c.set(3 + n * 6 + k, 3 + r, BLACK)
    c.edge(WHITE)
    return c, (9, 10)

def bits(c):
    """(mask, black) rows"""
    out = []
    for j, row in enumerate(c.p):
        m = b = 0
        for i, v in enumerate(row):
            m = m << 1 | (v != CLEAR)
            b = b << 1 | (v == BLACK or v == DOTS and (i + j) % 2 == 0 or v == LDOTS and i % 2 == 0 and j % 2 == 0)
        out.append((m, b))
    return out

PICS = []
for name, kit in (('solid', SOLID), ('outline', OUTLINE)):
    for back in (1, 0):
        for f in (0, 1): PICS.append(('%s %s, stride %d' % (name, 'back' if back else 'front', f), skater(kit, back, f)))
for name, kit in (('solid', SOLID), ('outline', OUTLINE)):
    for back in (1, 0): PICS.append(('%s goalie, %s' % (name, 'back' if back else 'front'), goalie(kit, back)))
PICS.append(('the puck', puck()))

FONT_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'font.txt')
FONT = {k: v.split('/') for k, v in (l.split() for l in open(FONT_FILE) if l.strip() and not l.startswith('//'))}
PICS.append(('the arrow over you', arrow()))
PICS.append(('calling for a pass', hey(FONT)))
PICS.append(('a broken stick on the ice', pieces()))
PICS.append(('without a stick', bare()))

TONES = '_:%#'           # a crest's two bits a pixel: white, a quarter dots, half dots, black (clear is white: it's on a white plate)

def crests():
    """the fourteen teams' crests: 16 rows of 4 bytes, then the mark's 7 rows of 2"""
    out, rows = [], [l.rstrip('\n') for l in open(os.path.join(ROOT, 'art', 'crests.txt')) if l.strip() and not l.startswith('//')]
    teams = [i for i, r in enumerate(rows) if r.startswith('team ')]
    for i in teams:
        big, small = rows[i + 1:i + 17], rows[i + 18:i + 25]
        assert rows[i + 17] == 'mark' and all(len(r) == 16 for r in big) and all(len(r) == 7 for r in small), rows[i]
        for r, n in [(r, 4) for r in big] + [(r + '.', 2) for r in small]:
            v = 0
            for c in r: v = v << 2 | TONES.index('_' if c == '.' else c)
            out += v.to_bytes(n, 'big')
    return len(teams), out

def main():
    data, info = [], []
    for name, (c, (ax, ay)) in PICS:
        # (trimmed to what's drawn; then whole bytes)
        js = [j for j in range(c.h) if any(c.p[j])]; is_ = [i for i in range(c.w) if any(c.p[j][i] for j in range(c.h))]
        j0, j1, i0, i1 = js[0], js[-1], is_[0], is_[-1]; w, h = i1 - i0 + 1, j1 - j0 + 1; nb = (w + 7) // 8
        info.append((nb, h, round(ax * SX + .5) - i0, round(ay * SY + .5) - j0, len(data)))
        for m, b in bits(c)[j0:j1 + 1]:
            for v in (m, b):
                v = (v >> (c.w - 1 - i1) & (1 << w) - 1) << (nb * 8 - w); data += list(v.to_bytes(nb, 'big'))
    # the file (numbers high byte first): "BRART", its version, how many pictures and teams; for each picture bytes a
    # row, rows, where its feet are (x, y), where it starts in the data; the data, each row's mask and then its
    # black; the crests; and last the whole file's length and "BRA1", to find it by from the end of the game's file
    teams, crest = crests()
    out = b'BRART' + bytes([1, len(PICS), teams]) + b''.join(struct.pack('>BBBBH', *i) for i in info)
    out += struct.pack('>H', len(data)) + bytes(data) + bytes(crest)
    out += bytes(-len(out) % 4)
    out += struct.pack('>I', len(out) + 8) + b'BRA1'
    with open(os.path.join(ROOT, 'art', 'bit-rink.art'), 'wb') as f: f.write(out)
    glyphs = {(' ' if k == 'space' else k): v for k, v in FONT.items()}
    with open(os.path.join(ROOT, 'src', 'font.h'), 'w') as f:
        f.write('/* SPDX-License-Identifier: GPL-2.0-only */\n/* made by tools/art/mkart.py from font.txt: change that, not this */\n')
        f.write('/* 5 x 7 letters, from space; a byte a row, the left dot the top bit */\nstatic const unsigned char font[%d] = {\n' % (59 * 7))
        for o in range(32, 91):
            g = glyphs.get(chr(o), glyphs[' ']); f.write('\t' + ' '.join('0x%02x,' % int((r.replace('#', '1').replace('.', '0') + '00000000')[:8], 2) for r in g) + '\n')
        f.write('};\n')
    print('%d pictures, %d teams, %d bytes' % (len(info), teams, len(out)))
    if len(sys.argv) > 2:
        W = sum(c.w + 6 for _, (c, _) in PICS); H = 52; img = [[150] * W for _ in range(H)]; x = 3
        for _, (c, _) in PICS:
            for j, (m, b) in enumerate(bits(c)):
                for i in range(c.w):
                    if m >> (c.w - 1 - i) & 1: img[j + 2][x + i] = 0 if b >> (c.w - 1 - i) & 1 else 255
            x += c.w + 6
        open(sys.argv[2], 'wb').write(b'P5 %d %d 255\n' % (W, H) + bytes(v for r in img for v in r))
main()
