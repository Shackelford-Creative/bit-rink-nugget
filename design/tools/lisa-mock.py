# SPDX-License-Identifier: GPL-2.0-only
"""mock.py: what Bit Rink would look like on a Lisa, made from the Mac version's own screens.
The rink's rows go to two thirds (the Lisa's pixels are half again as tall as they are wide),
the panels keep their rows, and it all sits in a 512 x 320 window on Nugget's Lisa desktop."""
import sys
from PIL import Image

def bits(name): return Image.open(name).convert('1')

def squash(im):
    """three rows to two: the first kept, the next two joined (black wins)"""
    w, h = im.size
    out = Image.new('1', (w, h * 2 // 3), 1)
    src, dst = im.load(), out.load()
    for y in range(out.size[1]):
        a = y // 2 * 3 + (y & 1)
        rows = [a] if not y & 1 else [a, a + 1]
        for x in range(w):
            dst[x, y] = 0 if any(src[x, r] == 0 for r in rows if r < h) else 255
    return out

def crowd(mac, w, h):
    """the stands: a piece of the Mac's, repeated"""
    tile = mac.crop((400, 280, 500, 340))
    out = Image.new('1', (w, h))
    for y in range(0, h, 60):
        for x in range(0, w, 100):
            out.paste(tile, (x, y))
    return out

def game(mac):
    win = mac.crop((0, 11, 512, 331))           # the panels and the stands, their rows kept
    win.paste(crowd(mac, 262, 320), (125, 0))   # the rink's place cleared
    rink = squash(mac.crop((125, 9, 387, 333))) # 324 rows to 216
    win.paste(rink, (125, (320 - rink.size[1]) // 2))
    return win

def menu(mac):
    return mac.crop((0, 15, 512, 335))

def lisa(desk, inside):
    out = desk.copy()
    out.paste(inside, (104, 42))
    return out.resize((720, 546), Image.NEAREST)  # as tall as a Lisa shows it

desk = bits(sys.argv[1])
shots = [lisa(desk, menu(bits(sys.argv[2]))), lisa(desk, game(bits(sys.argv[3])))]
sheet = Image.new('L', (720 * 2 + 60, 546 + 40), 200)
for i, s in enumerate(shots):
    sheet.paste(s.convert('L'), (20 + i * 740, 20))
sheet.save(sys.argv[4])
