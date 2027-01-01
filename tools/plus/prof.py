#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""prof.py PROFILE KERNEL_SYMS APP_SYMS [APP_TEXT_SIZE]: where the time went.

PROFILE is what PROF=file makes plus write; the symbol files are `nm -n` of
Nugget's vmlinux and of the game's .gdb file. The game's place in memory is
found by matching its code: the 64 KB with the most time above the kernel.
"""
import bisect, collections, sys

def syms(name, low=0):
    """[(address, name)] of the functions, from what nm printed"""
    out = []
    for line in open(name):
        p = line.split()
        if len(p) == 3 and p[1] in 'tTwW':
            out.append((int(p[0], 16), p[2]))
    return sorted(out)

prof = [(int(a, 16), int(c)) for a, c in (l.split() for l in open(sys.argv[1]))]
kern, app = syms(sys.argv[2]), syms(sys.argv[3])
base = int(sys.argv[4], 16)
total = sum(c for _, c in prof)
kend = max(a for a, _ in kern) + 0x400
aend = max(a for a, _ in app) + 0x400
count = collections.Counter()
for a, c in prof:
    if a < kend:
        t, name, a2 = kern, 'kernel', a
    elif base <= a < base + aend:
        t, name, a2 = app, 'game', a - base
    else:
        count['other programs'] += c
        continue
    i = bisect.bisect_right(t, (a2, '~')) - 1
    count[name + ' ' + (t[i][1] if i >= 0 else '?')] += c
for who in ('kernel', 'game', 'other'):
    print('%5.1f%% %s' % (100 * sum(c for n, c in count.items() if n.startswith(who)) / total, who))
for n, c in count.most_common(int(sys.argv[5]) if len(sys.argv) > 5 else 32):
    print('%5.1f%%   %s' % (100 * c / total, n))
