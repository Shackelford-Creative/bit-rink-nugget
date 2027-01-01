#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""mkfont.py: writes src/font.h, the letters, from font.txt."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = {k: v.split('/') for k, v in (l.split() for l in open(os.path.join(HERE, 'font.txt')) if l.strip() and not l.startswith('//'))}

if __name__ == '__main__':
    with open(os.path.join(HERE, '..', '..', 'src', 'font.h'), 'w') as f:
        f.write('/* SPDX-License-Identifier: GPL-2.0-only */\n/* made by tools/art/mkfont.py from font.txt: change that, not this */\n')
        f.write('/* 5 x 7 letters, from space; a byte a row, the left dot the top bit */\nstatic const unsigned char font[%d] = {\n' % (59 * 7))
        for o in range(32, 91):
            g = FONT.get('space' if o == 32 else chr(o), FONT['space'])
            f.write('\t' + ' '.join('0x%02x,' % int((r.replace('#', '1').replace('.', '0') + '00000000')[:8], 2) for r in g) + '\n')
        f.write('};\n')
