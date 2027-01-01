# SPDX-License-Identifier: GPL-2.0-only
"""prof.py GAME.elf PROF: each function's share of the time (run.sh with PROF=file)"""
import bisect, subprocess, sys

syms = sorted((int(a, 16), n) for a, t, n in
              (l.split() for l in subprocess.run(["m68k-linux-gnu-nm", sys.argv[1]], capture_output=True, text=True).stdout.splitlines())
              if t in "tT")
at, by = [a for a, _ in syms], {}
for l in open(sys.argv[2]):
    pc, n = l.split()
    name = syms[max(bisect.bisect_right(at, int(pc, 16)) - 1, 0)][1]
    by[name] = by.get(name, 0) + int(n)
total = sum(by.values())
for name, n in sorted(by.items(), key=lambda x: -x[1])[:20]:
    print(f"{100 * n / total:5.1f}%  {name}")
