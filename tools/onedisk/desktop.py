#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""desktop.py NUGDESK.C OUT.C, with the name in $GAME: Nugget's desktop as the one-disk game has
it: under its own name (Nugget asks that of anything shared), and the game
opened as soon as the desktop is up. The installer isn't offered. Each change
must find its place, so a newer Nugget that has moved on stops the build rather
than quietly losing one.
"""
import os
import sys

GAME = os.environ['GAME']

CHANGES = [
    ('"About Nugget Linux..."', '"About This Disk..."'),
    ('"Nugget Linux 68K 0.6"', f'"{GAME}, on Nugget Linux 68K 0.6"'),
    ('	{ "Nugget", "/", I_HD, VS_UNIX },', '	{ "%s", "/", I_HD, VS_UNIX },' % GAME),
    # (the disk hasn't the programs it copies floppies with)
    ('	{ "NuggetInstall", nuginstall },\n', ''),
    ('	tl("painted", 0);\n', '	tl("painted", 0);\n	sdk_scan();		/* (the game, the one app in /apps) */\n	sdk_run(0);\n'),
]


def main():
    """makes every change, each in the one place it belongs"""
    with open(sys.argv[1]) as f:
        s = f.read()
    for old, new in CHANGES:
        if s.count(old) != 1:
            sys.exit(f'desktop.py: {s.count(old)} places for {old!r}')
        s = s.replace(old, new)
    with open(sys.argv[2], 'w') as f:
        f.write(s)


main()
