#!/usr/bin/env python3
"""Show bytes of the relocated game image at a guest address.

    tools/peek.py ADDRESS [LENGTH] [--width N] [--str] [--gen DIR]

Reads gen/image.bin through the object table in gen/image.c, so addresses
are the ones in gen/code_*.c and the config. Rows show the bytes and the
same bytes as int16 values, which is how most of the game's tables read.
--str prints the zero-terminated strings in the range instead.
"""
import argparse
import os
import re
import struct
import sys


def load(gen):
    src = open(os.path.join(gen, 'image.c')).read()
    objs = [tuple(int(x, 0) for x in m.groups()) for m in re.finditer(
        r'\{\s*(0x[0-9a-f]+)u?,\s*(0x[0-9a-f]+)u?,\s*(0x[0-9a-f]+)u?,\s*(0x[0-9a-f]+)u?\s*\}', src)]
    blob = open(os.path.join(gen, 'image.bin'), 'rb').read()
    return objs, blob


def read(objs, blob, addr, n):
    for base, size, off, _flags in objs:
        if base <= addr < base + size:
            n = min(n, base + size - addr)
            return blob[off + addr - base:off + addr - base + n]
    sys.exit(f'{addr:#x} is not inside the image')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('addr', type=lambda s: int(s, 0))
    ap.add_argument('length', nargs='?', type=lambda s: int(s, 0), default=64)
    ap.add_argument('--width', type=int, default=16)
    ap.add_argument('--str', action='store_true')
    ap.add_argument('--gen', default='gen')
    a = ap.parse_args()
    objs, blob = load(a.gen)
    data = read(objs, blob, a.addr, a.length)
    if a.str:
        pos = 0
        for s in data.split(b'\0'):
            if s:
                print(f'{a.addr + pos:#x}  {s.decode("cp437")}')
            pos += len(s) + 1
        return
    for i in range(0, len(data), a.width):
        row = data[i:i + a.width]
        words = struct.unpack(f'<{len(row) // 2}h', row[:len(row) // 2 * 2])
        print(f'{a.addr + i:#x}  {row.hex(" ")}  {words}')


if __name__ == '__main__':
    main()
