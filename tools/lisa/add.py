#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""add.py DISK.image [OUT.image]: puts the game on a Nugget Linux hard disk for the Lisa.

DISK.image is Nugget's nugget-lisa.image, or your own copy of it with your files on: a
5 MB ProFile. It's only read. What's in the Games folder beside this script goes into the
disk's Games folder, and the whole is written to OUT.image, or beside the old one with the
game's name added. Everything else on the disk stays as it was, and a game that's there
already is replaced, so this also brings a new version.

Needs nothing but Python 3. The disk's files are in Nugget's own small filesystem, which
its lisa/pfs.c describes: a block that says what it is, a map with a number for each block
(the file's next one), and folders of 64 bytes an entry.
"""
import os
import struct
import sys

BLOCK, TAGS = 512, 20		# a ProFile's block has 20 bytes of its own in front
AREA = 4096			# the files start after the blocks Nugget starts from
FREE, END, KEPT = 0, 0xffff, 0xfffe	# what the map says of a block, if not the next one
ENTRY = struct.Struct('>48sIHHc7x')	# name, size, first block, mode, kind
HEAD = struct.Struct('>8sIIHH')


class Trouble(Exception):
    """what's wrong, in words for whoever runs this"""


class Disk:
    """a ProFile's files. Names are as on the desktop, with : between ('Games:Chess')"""

    def __init__(self, data):
        self.data = bytearray(data)
        size = BLOCK + TAGS
        if len(data) % size or len(data) // size <= AREA or self.block(0)[:8] != b'NUGPFS1\0':
            raise Trouble("that isn't a Nugget Linux hard disk for the Lisa (nugget-lisa.image)")
        _, self.count, self.changes, blocks, self.root = HEAD.unpack(self.block(0)[:HEAD.size])
        if AREA + self.count > len(data) // size or not blocks < self.root < self.count <= blocks * 256:
            raise Trouble('the disk is damaged: its first block makes no sense')
        self.map = list(struct.unpack('>%dH' % self.count, b''.join(self.block(1 + i) for i in range(blocks))[:2 * self.count]))

    def block(self, n, to=None):
        """a block's bytes, or puts new ones there"""
        at = (AREA + n) * (BLOCK + TAGS) + TAGS
        if to is not None:
            self.data[at:at + BLOCK] = to.ljust(BLOCK, b'\0')
        return bytes(self.data[at:at + BLOCK])

    def chain(self, first):
        """the blocks of a file or folder, in order"""
        got, n = [], first
        while n not in (FREE, END):
            if n >= self.count or len(got) > self.count:
                raise Trouble('the disk is damaged: a file goes on forever')
            got.append(n)
            n = self.map[n]
        return got

    def entries(self, folder):
        """(block, place in it, name, size, first, mode, kind) of each thing in it; free places have no name"""
        for b in self.chain(folder):
            data = self.block(b)
            for i in range(0, BLOCK, ENTRY.size):
                name, *rest = ENTRY.unpack_from(data, i)
                yield (b, i, name.split(b'\0')[0].decode('mac_roman'), *rest)

    def find(self, path):
        """the entry of a file or folder, or None"""
        folder, found = self.root, None
        for part in path.split(':'):
            if found:
                if found[6] != b'd':
                    return None
                folder = found[4]
            found = next((e for e in self.entries(folder) if e[2].lower() == part.lower()), None)
            if not found:
                return None
        return found

    def get(self, path):
        """a file's bytes, or None"""
        e = self.find(path)
        if not e or e[6] == b'd':
            return None
        return b''.join(self.block(b) for b in self.chain(e[4]))[:e[3]]

    def names(self, path=''):
        """what's in a folder ('': the top one)"""
        e = self.find(path) if path else None
        return [x[2] for x in self.entries(e[4] if e else self.root) if x[2]] if e or not path else []

    def room(self):
        """bytes free"""
        return self.map.count(FREE) * BLOCK

    def take(self, n):
        """n free blocks, one after another if there's such a stretch (it's read faster), chained: the first"""
        free = [b for b in range(self.root, self.count) if self.map[b] == FREE]
        if len(free) < n:
            raise Trouble("there isn't room on the disk: %d KB more would do" % ((n - len(free) + 1) // 2))
        if not n:
            return 0
        at = next((i for i in range(len(free) - n + 1) if free[i + n - 1] - free[i] == n - 1), 0)
        use = free[at:at + n]
        for b, after in zip(use, use[1:] + [END]):
            self.map[b] = after
        return use[0]

    def enter(self, folder, name, size, first, mode, kind):
        """a new entry in a folder, which gets a block more if it's full"""
        place = next((e for e in self.entries(folder) if not e[2]), None)
        if place:
            b, i = place[:2]
        else:
            last = self.chain(folder)[-1]
            b, i = self.take(1), 0
            self.map[last] = b
            self.block(b, b'')
        data = bytearray(self.block(b))
        ENTRY.pack_into(data, i, name.encode('mac_roman'), size, first, mode, kind)
        self.block(b, bytes(data))

    def put(self, path, data, program=False):
        """a file, over the one of that name if there is one; its folder's made if need be"""
        *above, name = path.split(':')
        if not 0 < len(name.encode('mac_roman')) < 32:
            raise Trouble('"%s" is too long a name' % name)
        folder = self.root
        if above:
            e = self.find(above[0])
            if not e:
                first = self.take(1)
                self.block(first, b'')
                self.enter(self.root, above[0], 0, first, 0o755, b'd')
                e = self.find(above[0])
            if e[6] != b'd':
                raise Trouble('"%s" on the disk isn\'t a folder' % above[0])
            folder = e[4]
        old = self.find(path)
        if old:
            if old[6] == b'd':
                raise Trouble('"%s" on the disk is a folder' % name)
            self.remove(path)
        first = self.take((len(data) + BLOCK - 1) // BLOCK)
        for i, b in enumerate(self.chain(first)):
            self.block(b, data[i * BLOCK:(i + 1) * BLOCK])
        self.enter(folder, name, len(data), first, 0o755 if program else 0o644, b'a' if program else b'f')

    def remove(self, path):
        """a file's entry and blocks, free again"""
        e = self.find(path)
        for b in self.chain(e[4]):
            self.map[b] = FREE
        was = bytearray(self.block(e[0]))
        was[e[1]:e[1] + ENTRY.size] = bytes(ENTRY.size)
        self.block(e[0], bytes(was))

    def whole(self):
        """the disk's bytes, its map and its count of changes written"""
        packed = struct.pack('>%dH' % self.count, *self.map)
        for i in range((len(packed) + BLOCK - 1) // BLOCK):
            self.block(1 + i, packed[i * BLOCK:(i + 1) * BLOCK])
        head = bytearray(self.block(0))
        struct.pack_into('>I', head, 12, (self.changes + 1) & 0xffffffff)
        self.block(0, bytes(head))
        return bytes(self.data)


def add(image, files):
    """the disk's bytes with the files, {name: bytes}, in its Games folder"""
    disk = Disk(image)
    for name, data in files.items():
        disk.put('Games:' + name, data, program=data.endswith(b'NUGAPP1\n'))
    return disk.whole()


def main():
    """the disk named, with the Games folder beside this script"""
    if len(sys.argv) not in (2, 3) or sys.argv[1].startswith('-'):
        sys.exit(__doc__)
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Games')
    disk = sys.argv[1]
    try:
        files = {}
        for name in sorted(os.listdir(here)):
            if not name.startswith('.'):
                with open(os.path.join(here, name), 'rb') as f:
                    files[name] = f.read()
        game = next((n for n in files if files[n].endswith(b'NUGAPP1\n')), 'game')
        base, ext = os.path.splitext(disk)
        out = sys.argv[2] if len(sys.argv) > 2 else base + '-' + game.lower().replace(' ', '-') + ext
        if os.path.exists(out) and os.path.samefile(out, disk):
            raise Trouble('give the new disk another name: the old one is left as it is')
        with open(disk, 'rb') as f:
            whole = add(f.read(), files)
        with open(out, 'wb') as f:
            f.write(whole)
    except (Trouble, OSError) as e:
        sys.exit('add.py: %s' % e)
    print('%s: %s, in its Games folder. %d KB free.' % (out, ' and '.join(files), Disk(whole).room() // 1024))


if __name__ == '__main__':
    main()
