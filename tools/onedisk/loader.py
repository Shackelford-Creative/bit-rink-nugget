#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""loader.py STAGE2.C OUT.C: Nugget's floppy loader with the disk's own name
over the progress bar ($GAME_TITLE)."""
import os
import sys

with open(sys.argv[1]) as f:
    s = f.read()
if s.count('"NUGGET LINUX")') != 1:
    sys.exit('loader.py: the name has moved')
with open(sys.argv[2], 'w') as f:
    f.write(s.replace('"NUGGET LINUX")', '"%s")' % os.environ['GAME_TITLE']))
