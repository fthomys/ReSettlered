"""Parser for DOS/4GW Linear Executable (LE) files.

Loads the objects at their preferred base addresses and applies every
internal fixup, so the result is a flat 32-bit image plus a list of all
relocation sites (which tell us exactly where code/data pointers live).
"""
import struct
from dataclasses import dataclass, field


@dataclass
class LEObject:
    index: int          # 1-based
    vsize: int
    base: int
    flags: int
    page_index: int     # 1-based
    page_count: int
    data: bytearray = field(default_factory=bytearray)

    @property
    def is_code(self):
        return bool(self.flags & 0x0004)

    @property
    def is_32bit(self):
        return bool(self.flags & 0x2000)

    @property
    def end(self):
        return self.base + self.vsize

    def describe(self):
        f = []
        if self.flags & 1: f.append('R')
        if self.flags & 2: f.append('W')
        if self.flags & 4: f.append('X')
        if self.flags & 0x2000: f.append('32')
        else: f.append('16')
        return f"obj{self.index} base={self.base:#010x} size={self.vsize:#x} flags={self.flags:#06x} [{' '.join(f)}]"


@dataclass
class Fixup:
    src: int            # linear address of the patched bytes
    kind: int           # source type (low nibble)
    target: int         # linear target address (object base + offset)
    target_obj: int
    target_off: int


class LEFile:
    def __init__(self, path, delta=0):
        self.path = path
        self.delta = delta
        with open(path, 'rb') as f:
            self.raw = f.read()
        raw = self.raw
        self.le_off = struct.unpack_from('<I', raw, 0x3C)[0]
        h = self.le_off
        if raw[h:h + 2] != b'LE':
            raise ValueError('not an LE executable')
        u32 = lambda o: struct.unpack_from('<I', raw, h + o)[0]
        self.num_pages = u32(0x14)
        self.eip_obj = u32(0x18)
        self.eip_off = u32(0x1C)
        self.esp_obj = u32(0x20)
        self.esp_off = u32(0x24)
        self.page_size = u32(0x28)
        self.last_page_size = u32(0x2C)
        self.obj_table = h + u32(0x40)
        self.num_objs = u32(0x44)
        self.page_table = h + u32(0x48)
        self.fixup_page_table = h + u32(0x68)
        self.fixup_record_table = h + u32(0x6C)
        self.num_imports = u32(0x74)
        self.data_pages = u32(0x80)        # file-relative
        self.auto_ds_obj = u32(0x94)
        self.stack_size = u32(0xAC)

        self.objects = []
        for i in range(self.num_objs):
            vsize, base, flags, pidx, pcnt, _ = struct.unpack_from('<6I', raw, self.obj_table + i * 24)
            self.objects.append(LEObject(i + 1, vsize, base + delta, flags, pidx, pcnt))

        self._load_pages()
        self.fixups = []
        self._parse_fixups()
        self._apply_fixups()

    def _page_file_offset(self, page_no):
        return self.data_pages + (page_no - 1) * self.page_size

    def _page_size_of(self, page_no):
        return self.last_page_size if page_no == self.num_pages else self.page_size

    def _load_pages(self):
        raw = self.raw
        # logical page (1-based, global) -> (object, offset within object)
        self.page_owner = {}
        for obj in self.objects:
            obj.data = bytearray(obj.vsize)
            for k in range(obj.page_count):
                logical = obj.page_index + k
                e = raw[self.page_table + (logical - 1) * 4: self.page_table + logical * 4]
                page_no = (e[0] << 16) | (e[1] << 8) | e[2]
                flags = e[3]
                self.page_owner[logical] = (obj, k * self.page_size)
                if flags != 0 or page_no == 0:
                    continue  # zero-filled / invalid page
                size = self._page_size_of(page_no)
                off = self._page_file_offset(page_no)
                dst = k * self.page_size
                chunk = raw[off:off + size]
                n = min(len(chunk), obj.vsize - dst)
                if n > 0:
                    obj.data[dst:dst + n] = chunk[:n]

    def _parse_fixups(self):
        raw = self.raw
        for logical in range(1, self.num_pages + 1):
            start = struct.unpack_from('<I', raw, self.fixup_page_table + (logical - 1) * 4)[0]
            end = struct.unpack_from('<I', raw, self.fixup_page_table + logical * 4)[0]
            if logical not in self.page_owner:
                continue
            obj, page_off = self.page_owner[logical]
            p = self.fixup_record_table + start
            pend = self.fixup_record_table + end
            while p < pend:
                src_type = raw[p]; flags = raw[p + 1]; p += 2
                if src_type & 0x20:
                    count = raw[p]; p += 1
                    srcoffs = None
                else:
                    srcoff = struct.unpack_from('<h', raw, p)[0]; p += 2
                    count = 1
                tt = flags & 3
                if tt != 0:
                    raise NotImplementedError(f'fixup target type {tt} (imports) at page {logical}')
                if flags & 0x40:
                    tobj = struct.unpack_from('<H', raw, p)[0]; p += 2
                else:
                    tobj = raw[p]; p += 1
                kind = src_type & 0x0F
                toff = 0
                if kind != 2:  # 16-bit selector fixups have no offset
                    if flags & 0x10:
                        toff = struct.unpack_from('<I', raw, p)[0]; p += 4
                    else:
                        toff = struct.unpack_from('<H', raw, p)[0]; p += 2
                if src_type & 0x20:
                    srcoffs = []
                    for _ in range(count):
                        srcoffs.append(struct.unpack_from('<h', raw, p)[0]); p += 2
                else:
                    srcoffs = [srcoff]
                tgt_obj = self.objects[tobj - 1]
                for so in srcoffs:
                    src = obj.base + page_off + so
                    self.fixups.append(Fixup(src, kind, tgt_obj.base + toff, tobj, toff))

    def _apply_fixups(self):
        for fx in self.fixups:
            self._apply_one(fx)

    def _apply_one(self, fx):
        if True:
            obj = self.object_at(fx.src)
            if obj is None:
                return
            off = fx.src - obj.base
            if fx.kind == 7:      # 32-bit offset
                if off + 4 <= obj.vsize:
                    struct.pack_into('<I', obj.data, off, fx.target & 0xFFFFFFFF)
            elif fx.kind == 8:    # 32-bit self-relative
                if off + 4 <= obj.vsize:
                    struct.pack_into('<I', obj.data, off, (fx.target - (fx.src + 4)) & 0xFFFFFFFF)
            elif fx.kind == 5:    # 16-bit offset
                if off + 2 <= obj.vsize:
                    struct.pack_into('<H', obj.data, off, fx.target & 0xFFFF)
            elif fx.kind == 2:    # 16-bit selector: patched by runtime (flat selector)
                pass
            elif fx.kind == 6:    # 16:32 pointer
                if off + 4 <= obj.vsize:
                    struct.pack_into('<I', obj.data, off, fx.target & 0xFFFFFFFF)
            else:
                pass

    def relocate_range(self, lo, hi, scale, new_base, split=False):
        """Move [lo, hi) to a new object at new_base with room to grow.

        The range keeps its contents and its alignment modulo 64 and gets
        `scale` times its size. With split=True it is first cut at every
        address the program references and each piece grows separately.
        All relocations into the range are retargeted, so the program uses
        the larger copy everywhere. Returns the new object.
        """
        if split:
            cuts = sorted({lo} | {f.target for f in self.fixups if lo <= f.target < hi})
            pieces = [(a, b) for a, b in zip(cuts, cuts[1:] + [hi])]
        else:
            pieces = [(lo, hi)]
        mapping = []
        cur = new_base
        data = bytearray()
        for a, b in pieces:
            cur += (a - cur) % 64            # same alignment as before
            size = (b - a) * scale
            mapping.append((a, b, cur))
            data += bytes(cur - new_base - len(data))
            data += self.read(a, b - a) + bytes(size - (b - a))
            cur += size
        obj = LEObject(len(self.objects) + 1, len(data), new_base, 0x2043, 0, 0, bytearray(data))
        self.objects.append(obj)
        moved = 0
        for fx in self.fixups:
            for a, b, n in mapping:
                if a <= fx.target < b:
                    fx.target = n + (fx.target - a)
                    self._apply_one(fx)
                    moved += 1
                    break
        return obj, len(pieces), moved

    def object_at(self, addr):
        for o in self.objects:
            if o.base <= addr < o.base + max(o.vsize, 1):
                return o
        return None

    @property
    def entry(self):
        return self.objects[self.eip_obj - 1].base + self.eip_off

    @property
    def initial_esp(self):
        return self.objects[self.esp_obj - 1].base + self.esp_off

    def read(self, addr, n):
        o = self.object_at(addr)
        off = addr - o.base
        return bytes(o.data[off:off + n])

    def u32(self, addr):
        return struct.unpack('<I', self.read(addr, 4))[0]


if __name__ == '__main__':
    import sys, collections
    le = LEFile(sys.argv[1])
    print(f'LE header at {le.le_off:#x}, pages={le.num_pages} pagesize={le.page_size:#x}')
    print(f'entry={le.entry:#010x} esp={le.initial_esp:#010x} autods=obj{le.auto_ds_obj} imports={le.num_imports}')
    for o in le.objects:
        print('  ' + o.describe())
    kinds = collections.Counter(f.kind for f in le.fixups)
    print('fixups:', len(le.fixups), dict(kinds))
    pairs = collections.Counter((le.object_at(f.src).index if le.object_at(f.src) else 0, f.target_obj) for f in le.fixups)
    print('src->tgt object pairs:', dict(pairs))
