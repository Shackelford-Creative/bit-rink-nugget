#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""test_add.py: tools/lisa/add.py, on small made-up Lisa disks"""
import os
import struct
import subprocess
import shutil
import sys
import tempfile

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(TOP, 'tools', 'lisa'))
import add  # noqa: E402

APP = b'a program ' * 200 + b'NUGAPP1\n'
checks = bad = 0


def check(ok, what):
    """counts it, and says what went wrong"""
    global checks, bad
    checks += 1
    if not ok:
        bad += 1
        print('FAIL', what)


def empty(blocks=300, games=True):
    """a disk as Nugget makes them: two blocks of map, the top folder, and a Games folder in it"""
    root = 1 + (blocks * 2 + 511) // 512
    data = bytearray((add.AREA + blocks + 50) * 532)
    for b in range(len(data) // 532):
        data[b * 532:b * 532 + 20] = bytes([b & 255]) * 20	# (the blocks' own bytes, to be left alone)
    fat = [add.KEPT] * root + [add.END] * (1 + games) + [0] * (blocks - root - 1 - games)

    def put(n, what):  # a block of the files
        at = (add.AREA + n) * 532 + 20
        data[at:at + len(what)] = what
    put(0, add.HEAD.pack(b'NUGPFS1\0', blocks, 1, root - 1, root) + b'ProFile')
    put(1, struct.pack('>%dH' % blocks, *fat))
    if games:
        put(root, add.ENTRY.pack(b'Games', 0, root + 1, 0o755, b'd'))
    return bytes(data)


def sound(image):
    """every block's in one file, or free, or the map's"""
    d = add.Disk(image)
    seen = set(range(d.root))

    def walk(folder):  # everything in it
        for b in d.chain(folder):
            check(b not in seen, 'block %d is in two files' % b)
            seen.add(b)
        for _, _, name, size, first, _, kind in d.entries(folder):
            if name and kind == b'd':
                walk(first)
            elif name:
                blocks = d.chain(first)
                check(len(blocks) == (size + 511) // 512, '%s has its blocks' % name)
                check(not seen & set(blocks), '%s shares a block' % name)
                seen.update(blocks)
    walk(d.root)
    check(all((d.map[b] == add.FREE) == (b not in seen) for b in range(d.count)), 'the map: no block lost, none used that it calls free')
    return d


def refused(image, files, word):
    """it says what's wrong, and not with a traceback"""
    try:
        add.add(image, files)
        check(False, 'refused: ' + word)
    except add.Trouble as e:
        check(word in str(e), 'says "%s": %s' % (word, e))


def main():
    """a new game, a new version, full and broken disks, and the script as a player runs it"""
    old = empty()
    one = add.add(old, {'Chess': APP, 'Chess Art': b'pictures'})
    d = sound(one)
    check(d.get('Games:Chess') == APP and d.get('games:chess art') == b'pictures', 'both are there')
    check(d.find('Games:Chess')[5:] == (0o755, b'a') and d.find('Games:Chess Art')[5:] == (0o644, b'f'), 'a program and a file')
    check(one[:add.AREA * 532] == old[:add.AREA * 532] and one[(add.AREA + 300) * 532:] == old[(add.AREA + 300) * 532:], 'what Nugget starts from, and its swap, are left alone')
    check(all(one[b * 532:b * 532 + 20] == old[b * 532:b * 532 + 20] for b in range(len(old) // 532)), "and the blocks' own bytes")
    check(d.changes == 2, 'the change is counted')
    two = add.add(one, {'Chess': APP[500:], 'Chess Art': b'new pictures' * 99})
    e = sound(two)
    check(e.get('Games:Chess') == APP[500:] and e.names('Games') == ['Chess', 'Chess Art'], 'a new version goes over the old')
    check(add.add(two, {'Chess': APP, 'Chess Art': b'pictures'}) and sound(add.add(two, {'Chess': APP, 'Chess Art': b'pictures'})).room() == d.room(), 'and no room is lost')
    many = {'Game %d' % i: b'%d' % i * 300 for i in range(20)}
    d = sound(add.add(one, many))
    check(len(d.names('Games')) == 22 and all(d.get('Games:' + n) == many[n] for n in many), 'a folder with more than a block holds')
    check(d.get('Games:Chess') == APP, 'the others are as they were')
    d = sound(add.add(empty(games=False), {'Chess': APP}))
    check(d.names() == ['Games'] and d.get('Games:Chess') == APP, 'no Games folder: it makes one')
    # a disk in pieces
    full = add.Disk(add.add(old, {'%d' % i: bytes(512) for i in range(240)}))
    for i in range(0, 240, 2):
        full.remove('Games:%d' % i)
    d = sound(add.add(full.whole(), {'Chess': APP * 15}))
    check(d.get('Games:Chess') == APP * 15, 'in the room between other files')
    check(d.get('Games:Nothing') is None and d.get('Nothing:Chess') is None and d.get('Games:Chess:x') is None, 'what is not there')

    refused(b'', {}, "isn't a Nugget Linux hard disk")
    refused(bytes(len(old)), {}, "isn't a Nugget Linux hard disk")
    refused(old[:-1], {}, "isn't a Nugget Linux hard disk")
    refused(old, {'Chess': bytes(300 * 512)}, 'room')
    refused(old, {'C' * 32: b''}, 'too long')
    loop = bytearray(one)
    at = (add.AREA + 1) * 532 + 20 + 2 * add.Disk(one).find('Games:Chess')[4]
    loop[at:at + 2] = struct.pack('>H', add.Disk(one).find('Games:Chess')[4])
    refused(bytes(loop), {'Chess': APP}, 'damaged')

    # as a player runs it
    w = tempfile.mkdtemp()
    os.mkdir(w + '/Games')
    shutil.copy(os.path.join(TOP, 'tools', 'lisa', 'add.py'), w)
    for name, data in (('Ice Chess', APP), ('Ice Chess Art', b'pictures'), ('.DS_Store', b'')):
        with open(w + '/Games/' + name, 'wb') as f:
            f.write(data)
    with open(w + '/nugget-lisa.image', 'wb') as f:
        f.write(old)

    def run(*args):  # the script, by itself
        return subprocess.run([sys.executable, w + '/add.py', *args], capture_output=True, text=True)
    p = run(w + '/nugget-lisa.image')
    with open(w + '/nugget-lisa.image', 'rb') as f:
        check(f.read() == old, 'the old disk is left as it was')
    with open(w + '/nugget-lisa-ice-chess.image', 'rb') as f:
        check(add.Disk(f.read()).names('Games') == ['Ice Chess', 'Ice Chess Art'], 'the new one has the game: ' + p.stdout + p.stderr)
    check(run(w + '/nugget-lisa.image', w + '/nugget-lisa.image').returncode, 'not over the old one')
    p = run(w + '/nothing.image')
    check(p.returncode and p.stderr.startswith('add.py:'), 'no such disk: ' + p.stderr)
    shutil.rmtree(w)
    print("adding to a Lisa's disk: %d checks, %d failed" % (checks, bad))
    sys.exit(bad > 0)


main()
