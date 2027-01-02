#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""mkfont.py: writes src/font.h, the letters, from font.txt, and the Lisa's from font-lisa.txt."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
def read(name):
    return {k: v.split('/') for k, v in (l.split() for l in open(os.path.join(HERE, name)) if l.strip() and not l.startswith('//'))}
FONT, FONT_LISA = read('font.txt'), read('font-lisa.txt')

if __name__ == '__main__':
    with open(os.path.join(HERE, '..', '..', 'src', 'font.h'), 'w') as f:
        f.write('/* SPDX-License-Identifier: GPL-2.0-only */\n/* made by tools/art/mkfont.py from font.txt: change that, not this */\n')
        for rows, font, when in ((7, FONT, '#ifndef LISA'), (5, FONT_LISA, '#else')):
            f.write('%s\n#define FONT_ROWS\t%d\n' % (when, rows))
            f.write('/* 5 x %d letters, from space; a byte a row, the left dot the top bit */\nstatic const unsigned char font[%d] = {\n' % (rows, 59 * rows))
            for o in range(32, 91):
                g = font.get('space' if o == 32 else chr(o), font['space'])
                assert len(g) == rows and all(len(r) == 5 for r in g), chr(o)
                f.write('\t' + ' '.join('0x%02x,' % int((r.replace('#', '1').replace('.', '0') + '00000000')[:8], 2) for r in g) + '\n')
            f.write('};\n')
        f.write('#endif\n')
