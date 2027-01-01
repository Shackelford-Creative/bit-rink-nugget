#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""mktables.py: writes src/tables.h, the lookup tables of fixed.c and engine.c."""
import math, os
def arr(name, t, vals):
    """the numbers as an array of C, twelve a line"""
    out = 'static const %s %s[%d] = {\n' % (t, name, len(vals))
    for i in range(0, len(vals), 12):
        out += '\t' + ' '.join('%d,' % v for v in vals[i:i + 12]) + '\n'
    return out + '};\n'
# by the slope of a line, its shorter side over the longer, in 256ths: the two
# sides of its direction (1 = 16384), and how much longer than the longer side
# it is, in 65536ths; then nothing, to make eight bytes of it. (Each for the
# middle of what rounds down to it.)
slope = [(s, math.hypot(1, s)) for s in [(i + .5) / 256 for i in range(256)] + [1]]
along = [v for s, l in slope for v in (round(16384 / l), round(16384 * s / l), round(65536 * (l - 1)), 0)]
along[1] = along[2] = 0		# (straight along is just that)
along[0] = 16384
sine = [round(16384 * math.sin(i * math.pi / 128)) for i in range(65)]
# -ln(1 - u) for u evenly through 0 .. 0.98, in 1/256
logs = [round(-math.log(1 - .98 * (i + .5) / 32) * 256) for i in range(32)]
# t^0.8, 1 = 4096, t in 64ths
p8 = [round(4096 * (i / 64) ** .8) for i in range(65)]
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.h'), 'w') as f:
    f.write('/* SPDX-License-Identifier: GPL-2.0-only */\n/* made by mktables.py: change that, not this */\n')
    f.write(arr('along', 'u16', along) + arr('sine', 'i16', sine))
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables_draw.h'), 'w') as f:
    f.write('/* SPDX-License-Identifier: GPL-2.0-only */\n/* made by mktables.py: change that, not this */\n')
    f.write(arr('wait_log', 'i16', logs) + arr('pow8', 'i16', p8))
