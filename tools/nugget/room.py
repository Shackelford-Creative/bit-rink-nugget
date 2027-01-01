#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""room.py MKDISK.py DISK.dsk NAME: gives the floppy that Nugget's sdk/mkdisk.py made room to
save on, and writes its .image again to match.

A Mac disk's catalog, its list of files, grows a step at a time, and the disk says how
large a step is. machfs, which mkdisk.py uses, makes the catalog just large enough and the
step one block of 512 bytes. The first new file can need two at once: then Nugget can't
make it, and leaves the catalog damaged. So the step is made 6 KB, which is what a Mac gives
an 800K disk.
"""
import importlib.util
import sys

STEP = 6 * 1024
# where a disk's own description is, and the copy of it near the end
HEADS = (1024, 800 * 1024 - 1024)


def roomy(disk):
    """the disk's bytes, with the larger step for the catalog and for the list of pieces"""
    disk = bytearray(disk)
    for at in HEADS:
        if disk[at:at + 2] != b'BD':
            sys.exit('room.py: not an 800K Mac disk')
        disk[at + 74:at + 82] = STEP.to_bytes(4, 'big') * 2
    return bytes(disk)


def main():
    mkdisk, path, name = sys.argv[1:]
    spec = importlib.util.spec_from_file_location('mkdisk', mkdisk)
    nugget = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(nugget)
    with open(path, 'rb') as f:
        disk = roomy(f.read())
    with open(path, 'wb') as f:
        f.write(disk)
    with open(path[:-4] + '.image', 'wb') as f:
        f.write(nugget.dc42(disk, name.encode('mac_roman')))


if __name__ == '__main__':
    main()
