#!/usr/bin/env python3
"""mktables.py: writes src/tables.h, the lookup tables of fixed.c and engine.c."""
import math, os
def arr(name, t, vals):
    out = 'static const %s %s[%d] = {\n' % (t, name, len(vals))
    for i in range(0, len(vals), 12):
        out += '\t' + ' '.join('%d,' % v for v in vals[i:i + 12]) + '\n'
    return out + '};\n'
# 2^25 / length for a squared length of (i + 1/2) << 15; i below 32 never happens
inv = [0] * 32 + [round(2 ** 25 / math.sqrt((i + .5) * 32768)) for i in range(32, 256)]
sine = [round(16384 * math.sin(i * math.pi / 128)) for i in range(65)]
# -ln(1 - u) for u evenly through 0 .. 0.98, in 1/256
logs = [round(-math.log(1 - .98 * (i + .5) / 32) * 256) for i in range(32)]
# t^0.8, 1 = 4096, t in 64ths
p8 = [round(4096 * (i / 64) ** .8) for i in range(65)]
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.h'), 'w') as f:
    f.write('/* made by mktables.py: change that, not this */\n')
    f.write(arr('inv_len', 'i16', inv) + arr('sine', 'i16', sine))
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables_draw.h'), 'w') as f:
    f.write('/* made by mktables.py: change that, not this */\n')
    f.write(arr('wait_log', 'i16', logs) + arr('pow8', 'i16', p8))
