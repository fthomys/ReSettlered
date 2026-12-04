#!/usr/bin/env python3
"""Take the free-game maps from a "Die Siedler DS" cartridge image.

    tools/dsmaps.py ROM.nds [--out DIR]

The DS version keeps the PC game's files in its NitroFS file system,
unpacked. Next to the PC maps it has 107 own maps (.swd) that no PC
version ships, in data/worlds and data/flodder. They are in the PC
format and run in the PC game as they are; this tool copies them into
the player's data folder, where ReSettlered lists them in the map
chooser's "Siedler DS" section.

On the way it repairs what would keep the PC game from showing a map:

- file names longer than DOS's 8.3 (4FUERSTEN.SWD): the game's directory
  search does not see them, so they get a shorter name;
- a header whose width and height disagree with the map data (LAVALND1):
  the chooser shows the header, the game plays the data, so the header
  takes the data's size;
- the same map twice under two names: written once.

The default output folder is the one ReSettlered uses (SDL's pref path):
~/.local/share/ReSettlered/dsmaps on Linux, Application Support on macOS,
%APPDATA% on Windows. The maps belong to the owner of the cartridge, so
the tool refuses to write into the source checkout, and the cartridge
image is only read. Only the Python standard library is needed.
"""
import argparse
import hashlib
import os
import re
import struct
import sys
from pathlib import Path

MAP_DIRS = ("data/worlds", "data/flodder")
SIGNATURE = b"WORLD_V1.0"
# Where the map data starts: after the fixed header and the area table
DATA_HEADER = 92 + 250 * 9
BLOCKS = 14


def data_folder():
    """The folder SDL_GetPrefPath("", "ReSettlered") names on this system"""
    if sys.platform == "win32":
        return Path(os.environ["APPDATA"]) / "ReSettlered"
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "ReSettlered"
    base = os.environ.get("XDG_DATA_HOME") or Path.home() / ".local" / "share"
    return Path(base) / "ReSettlered"


class Rom:
    """The file system of an NDS image: name table (FNT) and allocation
    table (FAT), as the cartridge header at 0x40 points to them"""

    def __init__(self, path):
        self.f = open(path, "rb")
        head = self.f.read(0x50)
        if len(head) < 0x50:
            raise ValueError("too short for a DS cartridge image")
        self.title = head[0:12].rstrip(b"\0").decode("ascii", "replace")
        self.code = head[12:16].decode("ascii", "replace")
        fnt_off, fnt_len, fat_off, fat_len = struct.unpack_from("<IIII", head, 0x40)
        self.fnt = self.read(fnt_off, fnt_len)
        fat = self.read(fat_off, fat_len)
        self.fat = [struct.unpack_from("<II", fat, i) for i in range(0, len(fat) - 7, 8)]
        if len(self.fnt) != fnt_len or len(self.fat) != fat_len // 8:
            raise ValueError("file tables past the end of the image")

    def read(self, offset, size):
        self.f.seek(offset)
        return self.f.read(size)

    def files(self, dir_id=0xF000, path=""):
        """(path, file id) of every file, depth first"""
        entry = 8 * (dir_id & 0xFFF)
        if entry + 8 > len(self.fnt):
            raise ValueError("broken name table")
        sub, first, _ = struct.unpack_from("<IHH", self.fnt, entry)
        p, fid = sub, first
        while p < len(self.fnt) and self.fnt[p]:
            kind = self.fnt[p]
            name = self.fnt[p + 1:p + 1 + (kind & 0x7F)].decode("latin-1")
            p += 1 + (kind & 0x7F)
            if kind & 0x80:
                child, = struct.unpack_from("<H", self.fnt, p)
                p += 2
                yield from self.files(child, path + name + "/")
            else:
                yield path + name, fid
                fid += 1

    def data(self, fid):
        start, end = self.fat[fid]
        return self.read(start, end - start)


def check_map(d):
    """The map's size from its data, or why it is not a map the game takes"""
    if not d.startswith(SIGNATURE):
        return None, "no WORLD_V1.0 signature"
    if len(d) < DATA_HEADER + 10:
        return None, "cut short"
    tag, _, w, h = struct.unpack_from("<HIHH", d, DATA_HEADER)
    if tag != 0x2711 or not w or not h:
        return None, "no map data header"
    p = DATA_HEADER + 10
    for i in range(BLOCKS):
        if p + 16 > len(d):
            return None, f"block {i} missing"
        tag, _, bw, bh, _, size = struct.unpack_from("<HIHHHI", d, p)
        if tag != 0x2710 or (bw, bh) != (w, h) or size != w * h:
            return None, f"block {i} does not fit the map"
        p += 16 + size
    if p >= len(d):
        return None, "cut short after the blocks"
    return (w, h), None


def short_name(name, taken):
    """An 8.3 name the game's directory search sees, not in `taken`"""
    stem = re.sub(r"[^A-Z0-9_-]", "", Path(name).stem.upper()) or "MAP"
    # Vowels go first from the back (4FUERSTEN -> 4FUERSTN), so the name
    # stays readable; what is still too long is cut.
    while len(stem) > 8:
        cut = max((i for i, c in enumerate(stem) if c in "AEIOU" and i), default=None)
        stem = stem[:cut] + stem[cut + 1:] if cut is not None else stem[:8]
    n, base = 1, stem
    while stem + ".SWD" in taken:
        stem = base[:8 - len(str(n))] + str(n)
        n += 1
    return stem + ".SWD"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("rom", help="the cartridge image (.nds) of Die Siedler DS")
    ap.add_argument("--out", type=Path, help="target folder (default: dsmaps in the data folder)")
    args = ap.parse_args()

    out = (args.out or data_folder() / "dsmaps").resolve()
    checkout = Path(__file__).resolve().parent.parent
    if (checkout / ".git").exists() and out.is_relative_to(checkout):
        sys.exit(f"{out} is inside the source checkout; the maps belong to the "
                 "cartridge's owner and are never committed. Pick a folder outside it.")

    try:
        rom = Rom(args.rom)
        files = [(p, fid) for p, fid in rom.files()
                 if p.lower().rsplit("/", 1)[0] in MAP_DIRS and p.lower().endswith(".swd")]
    except (OSError, ValueError, struct.error) as e:
        sys.exit(f"{args.rom}: not a readable DS cartridge image ({e})")
    if rom.title != "THE SETTLERS" or not files:
        sys.exit(f"{args.rom}: not a cartridge image of Die Siedler DS")

    out.mkdir(parents=True, exist_ok=True)
    taken, seen, written = set(), {}, 0
    for path, fid in sorted(files):
        d = bytearray(rom.data(fid))
        size, problem = check_map(d)
        src = path.split("/", 1)[1]
        if problem:
            print(f"skipped {src}: {problem}")
            continue
        if struct.unpack_from("<HH", d, 30) != size:
            struct.pack_into("<HH", d, 30, *size)
        digest = hashlib.sha1(d).hexdigest()
        if digest in seen:
            print(f"skipped {src}: the same map as {seen[digest]}")
            continue
        name = short_name(Path(path).name, taken)
        taken.add(name)
        seen[digest] = src
        (out / name).write_bytes(d)
        written += 1
        title = d[10:30].split(b"\0")[0].decode("cp437").strip()
        renamed = f" (was {Path(path).name})" if name != Path(path).name.upper() else ""
        print(f"{name:12} {title:20} {size[0]}x{size[1]}, {d[35]} players{renamed}")
    print(f"{written} maps in {out} (cartridge {rom.title}, {rom.code})")


if __name__ == "__main__":
    main()
