#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""add-art.py PROGRAM ART OUT: the game's file, from the program that Nugget's
build-app.sh made and the pictures (art/bit-rink.art). They go at the end,
before the 8 bytes that tell the desktop it's an app: read_art in
src/plat_mac.c finds them there."""
import os, struct, sys

TRAILER = b'NUGAPP1\n'

def join(program, art):
    """the finished file's bytes; stops if either isn't what it should be"""
    if not program.endswith(TRAILER):
        sys.exit('add-art.py: that is not an app from build-app.sh')
    if not art.startswith(b'BRART') or art[-4:] != b'BRA1' or struct.unpack('>I', art[-8:-4])[0] != len(art):
        sys.exit('add-art.py: those are not pictures from mkart.py')
    if program[:-8].endswith(b'BRA1'):
        sys.exit('add-art.py: it has pictures already')
    return program[:-8] + art + TRAILER

if __name__ == '__main__':
    program, art, out = sys.argv[1:]
    data = join(open(program, 'rb').read(), open(art, 'rb').read())
    with open(out + '.new', 'wb') as f:
        f.write(data)
    os.chmod(out + '.new', 0o755)
    os.replace(out + '.new', out)
    print('%s: %d bytes, %d of them pictures' % (out, len(data), os.path.getsize(art)))
