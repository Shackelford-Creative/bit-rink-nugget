#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""plain.py: writes tools/art/plain.art, and plain-lisa.art for the Lisa: plain
pictures that are under the GPL like the code. A fork can release its game with these, or start from them:
FORKING.md. They're simple shapes made here from nothing of Bit Rink's art."""
import os
from mkfont import FONT
from pack import pack, squash

HERE = os.path.dirname(os.path.abspath(__file__))

class Grid:
    """. clear, _ white, # black"""
    def __init__(s, w, h): s.w, s.h, s.p = w, h, [['.'] * w for _ in range(h)]
    def box(s, x0, y0, x1, y1, c, edge=None):
        """filled with c, and with edge a line around it; the last column and row are x1 - 1 and y1
        - 1"""
        for y in range(y0, y1):
            for x in range(x0, x1):
                s.p[y][x] = edge if edge and (x in (x0, x1 - 1) or y in (y0, y1 - 1)) else c
        return s
    def disk(s, cx, cy, r, c, edge):
        """a round one, the same way"""
        for y in range(s.h):
            for x in range(s.w):
                d = (x - cx) ** 2 + (y - cy) ** 2
                if d <= r * r: s.p[y][x] = edge if d > (r - 1.3) ** 2 else c
        return s
    def word(s, x, y, w, c, size=1):
        """letters from font.txt, each dot size x size"""
        for i, ch in enumerate(w):
            for r, row in enumerate(FONT[ch]):
                for k, on in enumerate(row):
                    if on == '#': s.box(x + (i * 6 + k) * size, y + r * size, x + (i * 6 + k + 1) * size, y + (r + 1) * size, c)
        return s
    def pic(s, fx, fy):
        """as pack.py wants it; (fx, fy): the spot that's put where the thing is on the ice"""
        return s.w, fx, fy, [(int(''.join('0' if c == '.' else '1' for c in r), 2), int(''.join('1' if c == '#' else '0' for c in r), 2)) for r in s.p]

def skater(dark, back, stride):
    """one of its two strides (0 and 1), from behind or in front; dark or light"""
    body, trim = ('#', '_') if dark else ('_', '#')
    g = Grid(28, 42)
    g.box(7, 28, 13, 38 - 2 * stride, body, '#').box(15, 28, 21, 36 + 2 * stride, body, '#')     # legs
    g.box(5, 38 - 2 * stride, 13, 40 - 2 * stride, '#').box(15, 36 + 2 * stride, 23, 38 + 2 * stride, '#')   # skates
    g.box(5, 12, 23, 29, body, '#').box(7, 23, 21, 25, trim)                                     # sweater
    g.disk(13.5, 7, 6.5, body, '#')
    if not back: g.box(10, 6, 18, 10, '_', '#')                                                  # a face
    g.box(24, 16, 26, 41, '#').box(18, 39, 26, 41, '#')                                          # stick
    return g.pic(13, 38)

def goalie(dark, back):
    """from behind or in front; dark or light"""
    body, trim = ('#', '_') if dark else ('_', '#')
    g = Grid(36, 38)
    g.box(6, 20, 17, 36, '_', '#').box(19, 20, 30, 36, '_', '#')                                 # pads
    g.box(8, 10, 28, 24, body, '#').box(10, 19, 26, 21, trim)
    g.box(1, 13, 8, 22, '_', '#').box(28, 13, 35, 22, '_', '#')                                  # gloves
    g.disk(17.5, 6, 5.5, body, '#')
    if not back: g.box(14, 5, 22, 9, '_', '#')
    return g.pic(18, 34)

def crest(n):
    """a letter for each team, on a disk"""
    dark = n & 1
    big = Grid(16, 16).disk(7.5, 7.5, 7.6, '#' if dark else '_', '#').word(5, 4, chr(65 + n), '_' if dark else '#')
    return [''.join(r) for r in big.p], [''.join(r) for r in Grid(7, 7).word(1, 0, chr(65 + n), '#').p]

pics = [skater(dark, back, f) for dark in (1, 0) for back in (1, 0) for f in (0, 1)]
pics += [goalie(dark, back) for dark in (1, 0) for back in (1, 0)]
pics.append(Grid(9, 7).box(0, 1, 9, 6, '#').pic(4, 3))                                           # the puck
arrow = Grid(15, 8)
for y in range(8): arrow.box(y, y, 15 - y, y + 1, '#')
pics.append(arrow.pic(7, 8))                                                                     # over you
pics.append(Grid(27, 15).box(0, 0, 27, 12, '#').box(12, 12, 15, 15, '#').word(2, 2, 'HEY!', '_').pic(13, 16))
pics.append(Grid(23, 7).box(0, 0, 10, 3, '#').box(13, 4, 23, 7, '#').pic(11, 4))                 # a broken stick
pics.append(Grid(31, 16).box(0, 0, 31, 12, '_', '#').box(5, 5, 13, 7, '#').box(18, 5, 26, 7, '#').box(14, 12, 17, 16, '#').pic(15, 16))

# (the Lisa's players and puck have two rows where the Mac's have three; the bubbles are letters, and the same)
lisa = [(w, x, y * 2 // 3, squash(rows)) for w, x, y, rows in pics[:13]] + pics[13:]
for name, these in (('plain.art', pics), ('plain-lisa.art', lisa)):
    with open(os.path.join(HERE, name), 'wb') as f:
        f.write(pack(these, [crest(n) for n in range(14)]))
