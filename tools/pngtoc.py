#!/usr/bin/env python3
"""Turn PNG pictures into a C table of RGBA pixels, for the window icon.

    tools/pngtoc.py assets/icon-*.png > build/icon.c

The build runs this, so it uses the standard library only (zlib for the
PNG data) and reads what tools/logo.py writes: 8-bit RGBA, not
interlaced. The largest picture comes first, as SDL takes the first
one as the icon and the others as its smaller sizes.
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"{path}: not a PNG file")
    p, idat, head = 8, b"", None
    while p < len(data):
        n, kind = struct.unpack_from(">I4s", data, p)
        body = data[p + 8:p + 8 + n]
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        p += 12 + n
    w, h, depth, color, _, _, interlace = head
    if depth != 8 or color != 6 or interlace:
        sys.exit(f"{path}: needs 8-bit RGBA without interlacing (tools/logo.py writes that)")
    raw, stride = zlib.decompress(idat), 4 * w
    out, prev = bytearray(), bytearray(stride)
    for y in range(h):
        kind = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if kind == 1:
                line[i] = (line[i] + a) & 255
            elif kind == 2:
                line[i] = (line[i] + b) & 255
            elif kind == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif kind == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pred = a if pa <= pb and pa <= pc else b if pb <= pc else c
                line[i] = (line[i] + pred) & 255
        out += line
        prev = line
    return w, h, bytes(out)


def main():
    pictures = sorted((read_png(p) for p in sys.argv[1:]), key=lambda pic: -pic[0])
    print("/* Made by tools/pngtoc.py from assets/icon-*.png at build time. */")
    print('#include "icon.h"\n')
    for w, h, rgba in pictures:
        print(f"static const unsigned char icon_{w}x{h}[] = {{")
        for i in range(0, len(rgba), 24):
            print("    " + ",".join(str(b) for b in rgba[i:i + 24]) + ",")
        print("};\n")
    print("const IconImage icon_images[] = {")
    for w, h, _ in pictures:
        print(f"    {{{w}, {h}, icon_{w}x{h}}},")
    print("};")
    print(f"const int icon_count = {len(pictures)};")


if __name__ == "__main__":
    main()
