#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""mkhd.py IMAGE.bin OUT.hda: a 5 MB SCSI hard disk for the stand-in (plus -h),
laid out as Nugget's own (floppy/mkhda.py, mkfloppy.py --size): a partition map,
then the volume Nugget HD with the system in a file and the Applications and
Games folders. The stand-in starts IMAGE.bin itself, so there's no driver and
no boot code: this is not a disk to start a real Mac from.

mkhd.py --list OUT.hda: what's on it. Needs machfs.
"""
import struct
import sys

import machfs

SIZE = 5 * 1024 * 1024
START = 96


def entry(first, size, name, kind):
    """one 512-byte entry of the partition map"""
    e = struct.pack('>2sHIII32s32sIII', b'PM', 0, 2, first, size, name, kind, 0, size, 0x37)
    return e.ljust(512, b'\0')


def make(image, out):
    """the disk, with the system from image on it"""
    vol = machfs.Volume()
    vol.name = 'Nugget HD'
    f = machfs.File()
    f.type, f.creator = b'BINA', b'????'
    with open(image, 'rb') as g:
        f.data = g.read()
    vol['Linux'] = f
    vol['Applications'] = machfs.Folder()
    vol['Games'] = machfs.Folder()
    data = vol.write(size=SIZE, align=512, desktopdb=False, bootable=False)
    head = struct.pack('>2sHI', b'ER', 512, START + SIZE // 512).ljust(512, b'\0')
    head += entry(1, 63, b'Apple', b'Apple_partition_map') + entry(START, SIZE // 512, b'Nugget HD', b'Apple_HFS')
    with open(out, 'wb') as g:
        g.write(head.ljust(START * 512, b'\0') + data)


def volume(data):
    """an HFS volume's {'Folder:Name': bytes}, folders with None"""
    vol = machfs.Volume()
    vol.read(data)
    return {':'.join(path): getattr(x, 'data', None) for path, x in vol.iter_paths()}


def files(hda):
    """what's on such a disk: as volume has it"""
    with open(hda, 'rb') as g:
        return volume(g.read()[START * 512:])


if __name__ == '__main__':
    if sys.argv[1] == '--list':
        for name, data in files(sys.argv[2]).items():
            print(name, '' if data is None else len(data))
    else:
        make(*sys.argv[1:3])
