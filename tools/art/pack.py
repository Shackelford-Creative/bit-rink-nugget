# SPDX-License-Identifier: GPL-2.0-only
"""pack.py: writes a file of pictures for the game to read. art/mkart.py and
tools/art/plain.py both use it.

The file, its numbers high byte first: "BRART", its version, how many pictures
and teams. For each picture: bytes a row, rows, where its feet are (x, y), and
where it starts in the data. Then the data's size and the data, each row's mask
and then its black; each team's crest and mark; and last the whole file's length
and "BRA1", which the game finds it by from the end of its own file."""
import struct

TONES = '_:%#'           # a crest's two bits a pixel: white, a quarter dots, half dots, black
PICS = 17                # (in the order draw.c has them: see art/mkart.py's PICS)

def squash(rows):
    """three rows to two, for the Lisa, whose pixels are taller: the first as it is, the next two as one
    (black where either is)"""
    return [rows[y // 2 * 3] if not y & 1 else tuple(a | b for a, b in zip(rows[y // 2 * 3 + 1], rows[y // 2 * 3 + 2]))
            for y in range(len(rows) * 2 // 3)]

def pack(pics, teams):
    """pics: (width, feet x, feet y, [(mask, black) a row, the left pixel the top bit]);
    teams: (16 rows of 16, 7 rows of 7), of TONES or . for clear, which is white on the crest's plate"""
    data, info = bytearray(), b''
    for w, x, y, rows in pics:
        nb = (w + 7) // 8
        info += struct.pack('>BBBBH', nb, len(rows), x, y, len(data))
        for row in rows:
            for v in row: data += (v << (nb * 8 - w)).to_bytes(nb, 'big')
    out = b'BRART' + bytes([1, len(pics), len(teams)]) + info + struct.pack('>H', len(data)) + data
    for big, small in teams:
        assert len(big) == 16 and len(small) == 7 and all(len(r) == 16 for r in big) and all(len(r) == 7 for r in small)
        for r, n in [(r, 4) for r in big] + [(r + '.', 2) for r in small]:
            v = 0
            for c in r: v = v << 2 | TONES.index('_' if c == '.' else c)
            out += v.to_bytes(n, 'big')
    out += bytes(-len(out) % 4)
    return out + struct.pack('>I', len(out) + 8) + b'BRA1'
