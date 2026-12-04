"""x86-32 decoding and control-flow analysis for an LE image.

Produces:
  insns      addr -> Insn for every instruction proven reachable
  funcs      set of function entry addresses
  tables     jump-table address -> list of targets
"""
import bisect
import capstone
from capstone import x86 as X

JCC = {'jo', 'jno', 'jb', 'jae', 'je', 'jne', 'jbe', 'ja', 'js', 'jns', 'jp', 'jnp',
       'jl', 'jge', 'jle', 'jg'}
LOOPS = {'loop', 'loope', 'loopne', 'jecxz', 'jcxz'}
# Instructions that practically never appear in this game's real code.
# Hitting one while validating a *speculative* entry point means "data".
JUNK = {'arpl', 'bound', 'into', 'insb', 'insw', 'insd', 'outsb', 'outsw', 'outsd',
        'clts', 'salc', 'int1', 'icebp', 'ud2', 'fisttp', 'femms', 'por', 'sldt',
        'sidt', 'aaa', 'aas', 'daa', 'das', 'xlatb', 'hlt', 'cmc', 'lds',
        'verr', 'lar', 'lsl', 'enter_bad'}
PLAUSIBLE_INTS = {0x03, 0x10, 0x15, 0x16, 0x1a, 0x21, 0x2f, 0x31, 0x33, 0x386}

SEGS = {X.X86_REG_ES: 'es', X.X86_REG_CS: 'cs', X.X86_REG_SS: 'ss',
        X.X86_REG_DS: 'ds', X.X86_REG_FS: 'fs', X.X86_REG_GS: 'gs'}


class Insn:
    __slots__ = ('addr', 'size', 'mn', 'rep', 'lock', 'ops', 'raw', 'text',
                 'op16', 'ad16', 'segovr')

    def __init__(self, ci, md, mode16=False):
        self.addr = ci.address
        self.size = ci.size
        words = ci.mnemonic.split()
        self.rep = None
        self.lock = False
        for w in words[:-1]:
            if w in ('rep', 'repe', 'repz'):
                self.rep = 'rep'
            elif w in ('repne', 'repnz'):
                self.rep = 'repne'
            elif w == 'lock':
                self.lock = True
        self.mn = words[-1]
        self.raw = bytes(ci.bytes)
        self.text = f'{ci.mnemonic} {ci.op_str}'.strip()
        pfx = ci.prefix
        # effective sizes: the 66h/67h prefixes toggle the mode's default
        self.op16 = (pfx[2] == 0x66) != mode16
        self.ad16 = (pfx[3] == 0x67) != mode16
        self.segovr = {0x26: 'es', 0x2e: 'cs', 0x36: 'ss', 0x3e: 'ds', 0x64: 'fs', 0x65: 'gs'}.get(pfx[1])
        ops = []
        for op in ci.operands:
            if op.type == X.X86_OP_REG:
                ops.append(('reg', op.size, ci.reg_name(op.reg)))
            elif op.type == X.X86_OP_IMM:
                ops.append(('imm', op.size, op.imm & 0xFFFFFFFF))
            elif op.type == X.X86_OP_MEM:
                m = op.mem
                seg = SEGS.get(m.segment)
                ops.append(('mem', op.size, seg,
                            ci.reg_name(m.base) if m.base else None,
                            ci.reg_name(m.index) if m.index else None,
                            m.scale, m.disp & 0xFFFFFFFF))
            else:
                ops.append(('?', op.size, None))
        self.ops = ops

    @property
    def end(self):
        return self.addr + self.size

    def __repr__(self):
        return f'{self.addr:08x}: {self.text}'


class Image:
    """Flat view of the loaded LE objects."""

    def __init__(self, le):
        self.le = le
        self.objs = sorted(le.objects, key=lambda o: o.base)
        self.code_objs = [o for o in self.objs if o.is_code]
        self.fixup_at = {}          # src addr -> Fixup
        for f in le.fixups:
            self.fixup_at[f.src] = f
        # runs of >= 3 consecutive dword fixups pointing into code = tables
        self.table_runs = []
        srcs = sorted(a for a, f in self.fixup_at.items()
                      if f.kind == 7 and self.is_code(a) and self.is_code(f.target))
        i = 0
        while i < len(srcs):
            j = i
            while j + 1 < len(srcs) and srcs[j + 1] == srcs[j] + 4:
                j += 1
            if j - i + 1 >= 3:
                self.table_runs.append((srcs[i], srcs[j] + 4))
            i = j + 1
        self.table_bytes = set()
        for a, e in self.table_runs:
            self.table_bytes.update(range(a, e))

    def straddles(self, a, e):
        """A fixup that is not fully contained in [a, e) but overlaps it."""
        fa = self.fixup_at
        for s in range(a - 3, e):
            if s in fa:
                n = 2 if fa[s].kind == 5 else (6 if fa[s].kind == 6 else 4)
                if s < a or s + n > e:
                    return True
        return False

    def obj(self, a):
        for o in self.objs:
            if o.base <= a < o.end:
                return o
        return None

    def is_code(self, a):
        return any(o.base <= a < o.end for o in self.code_objs)

    def bytes_at(self, a, n):
        o = self.obj(a)
        if o is None:
            return b''
        off = a - o.base
        return bytes(o.data[off:min(off + n, o.vsize)])

    def u32(self, a):
        b = self.bytes_at(a, 4)
        return int.from_bytes(b, 'little') if len(b) == 4 else None


class RawImage:
    """A flat binary without relocations (a real-mode driver file),
    addressed by its offsets."""

    def __init__(self, data):
        self.data = bytes(data)
        self.fixup_at = {}
        self.table_runs = []
        self.table_bytes = set()
        self.code_objs = []

    def is_code(self, a):
        return 0 <= a < len(self.data)

    def obj(self, a):
        return self if self.is_code(a) else None

    def bytes_at(self, a, n):
        return self.data[a:a + n] if self.is_code(a) else b''

    def u32(self, a):
        b = self.bytes_at(a, 4)
        return int.from_bytes(b, 'little') if len(b) == 4 else None

    def straddles(self, a, e):
        return False


class Analyzer:
    def __init__(self, le, log=print, img=None, mode16=False):
        self.img = img or Image(le)
        self.le = le
        self.log = log
        self.mode16 = mode16
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_16 if mode16 else capstone.CS_MODE_32)
        self.md.detail = True
        self.insns = {}          # addr -> Insn
        self.starts = []         # sorted insn addrs (rebuilt lazily)
        self.funcs = set()
        self.tables = {}         # table addr -> [targets]
        self.call_tables = {}    # table addr -> [targets] (call [x*4+tbl])
        self.data_ranges = []    # (start, end) known data inside code objects
        self.decode_cache = {}
        self.rejected = {}       # candidate -> reason
        self.extra_entries = set()

    def decode(self, a):
        if a in self.decode_cache:
            return self.decode_cache[a]
        r = None
        if self.img.is_code(a):
            b = self.img.bytes_at(a, 16)
            for ci in self.md.disasm(b, a, count=1):
                r = Insn(ci, self.md, self.mode16)
        self.decode_cache[a] = r
        return r

    def branch_target(self, ins):
        op = ins.ops[0] if ins.ops else None
        if op and op[0] == 'imm':
            return op[2]
        return None

    def find_table(self, ins, known):
        """Recognise `jmp/call [reg*4 + table]` or `[reg + table]`.

        Returns (table, targets) or None. Entries are the consecutive dword
        relocations at the table address that point into code.
        """
        if not ins.ops:
            return None
        op = ins.ops[0]
        if op[0] != 'mem':
            return None
        regs = [r for r in (op[3], op[4]) if r]
        if len(regs) != 1:
            return None
        tbl = op[6]
        if not self.img.is_code(tbl) and self.img.obj(tbl) is None:
            return None
        fx = self.img.fixup_at.get(tbl)
        if fx is None or fx.kind != 7 or not self.img.is_code(fx.target):
            return None
        idx = regs[0]
        bound = None
        if op[4] and op[5] == 4:
            for p in self.prev_insns(ins.addr, known, 6):
                if p.mn == 'cmp' and p.ops[0][0] == 'reg' and p.ops[1][0] == 'imm' and \
                        reg32(p.ops[0][2]) == reg32(idx):
                    bound = p.ops[1][2]
                    nxt = known.get(p.end) or self.decode(p.end)
                    if nxt is not None and nxt.mn == 'jae':
                        bound -= 1
                    break
        # Entries are consecutive dwords relocated into code. Call tables
        # may contain null slots (unused formats, AIL's mixer table), so
        # zeros are skipped; the table ends before the first slot that is
        # neither, and trailing zeros do not belong to it.
        targets = []
        n = 0
        last = -1
        while n < 4096:
            ea = tbl + 4 * n
            if bound is not None and n > bound:
                break
            if n > 0 and (ea in known or ea in self.insns or ea in self.tables or ea in self.call_tables):
                break
            fx = self.img.fixup_at.get(ea)
            if fx is not None and fx.kind == 7 and self.img.is_code(fx.target):
                targets.append(fx.target)
                last = n
            elif fx is None and self.img.u32(ea) == 0 and bound is None and ins.mn == 'call':
                targets.append(None)
            else:
                break
            n += 1
        targets = targets[:last + 1]
        if any(t is None for t in targets):
            targets = [t for t in targets if t is not None]
        if not targets:
            return None
        return tbl, targets

    def prev_insns(self, a, known, count):
        """Best effort: previous instructions by scanning back over known ones."""
        res = []
        cur = a
        for _ in range(count):
            found = None
            for k in range(1, 16):
                p = known.get(cur - k) or self.insns.get(cur - k)
                if p is not None and p.end == cur:
                    found = p
                    break
            if found is None:
                break
            res.append(found)
            cur = found.addr
        return res

    def explore(self, seeds, speculative, strict=True):
        """Recursive descent. Returns (ok, reason, new_insns, new_funcs, new_tables).

        speculative: fail instead of warning on anything that is not code.
        strict: also fail on instructions that are legal but rare (JUNK).
        """
        new = {}
        nfuncs = set()
        ntables = {}
        ncall_tables = {}
        stack = list(seeds)
        for s in seeds:
            nfuncs.add(s)
        seen = set()

        def known(a):
            return new.get(a) or self.insns.get(a)

        class KnownView(dict):
            def get(_, a, d=None):
                return known(a) or d

        kv = KnownView()

        while stack:
            a = stack.pop()
            while True:
                if a in seen or a in self.insns:
                    break
                if a in self.img.table_bytes or self.in_data(a, ntables):
                    if speculative:
                        return False, f'runs into data at {a:#x}', None, None, None, None
                    self.log(f'warning: control flow into data at {a:#x}')
                    break
                ins = self.decode(a)
                if ins is None:
                    if speculative:
                        return False, f'undecodable at {a:#x}', None, None, None, None
                    self.log(f'warning: undecodable instruction at {a:#x}')
                    break
                if self.img.straddles(ins.addr, ins.end) or self.bad_abs(ins):
                    if speculative:
                        return False, f'misdecode {ins}', None, None, None, None
                    self.log(f'warning: misdecoded instruction at {a:#x} ({ins.text}); path stopped')
                    break
                # overlap check against known instructions
                if self.overlaps(ins, new):
                    if speculative:
                        return False, f'overlap at {a:#x}', None, None, None, None
                    self.log(f'warning: overlapping instruction at {a:#x}')
                if speculative and strict and self.looks_junk(ins):
                    return False, f'junk {ins}', None, None, None, None
                seen.add(a)
                new[a] = ins
                mn = ins.mn
                if mn == 'jmp':
                    t = self.branch_target(ins)
                    if t is not None:
                        if not self.img.is_code(t):
                            if speculative:
                                return False, f'jmp outside code {ins}', None, None, None, None
                        else:
                            stack.append(t)
                    else:
                        tb = self.find_table(ins, kv)
                        if tb:
                            ntables[tb[0]] = tb[1]
                            stack.extend(tb[1])
                    break
                if mn in JCC or mn in LOOPS:
                    t = self.branch_target(ins)
                    if t is None or not self.img.is_code(t):
                        if speculative:
                            return False, f'bad branch {ins}', None, None, None, None
                    else:
                        stack.append(t)
                    a = ins.end
                    continue
                if mn == 'call':
                    t = self.branch_target(ins)
                    if t is not None:
                        if not self.img.is_code(t):
                            if speculative:
                                return False, f'call outside code {ins}', None, None, None, None
                        else:
                            nfuncs.add(t)
                            stack.append(t)
                    else:
                        tb = self.find_table(ins, kv)
                        if tb:
                            ncall_tables[tb[0]] = tb[1]
                            for t in tb[1]:
                                nfuncs.add(t)
                                stack.append(t)
                    if t is not None and t in self.noreturn:
                        break
                    a = ins.end
                    continue
                if mn in ('ret', 'retf', 'iretd', 'iret', 'hlt', 'ud2', 'int3'):
                    break
                if mn in ('ljmp',):
                    break
                a = ins.end
        return True, None, new, nfuncs, ntables, ncall_tables

    noreturn = set()

    def in_data(self, a, extra_tables=None):
        if a in self.img.table_bytes:
            return True
        for t, tg in self.tables.items():
            if t <= a < t + 4 * len(tg):
                return True
        for t, tg in self.call_tables.items():
            if t <= a < t + 4 * len(tg):
                return True
        if extra_tables:
            for t, tg in extra_tables.items():
                if t <= a < t + 4 * len(tg):
                    return True
        return False

    def overlaps(self, ins, new):
        for k in range(1, 16):
            p = new.get(ins.addr - k) or self.insns.get(ins.addr - k)
            if p is not None and p.end > ins.addr:
                return True
        for k in range(1, ins.size):
            if (ins.addr + k) in new or (ins.addr + k) in self.insns:
                return True
        return False

    def bad_abs(self, ins):
        """Absolute memory operand outside low memory without a relocation."""
        for op in ins.ops:
            if op[0] == 'mem' and op[3] is None and op[4] is None and op[6] >= 0x110000:
                if not self.has_fixup_in(ins):
                    return True
        return False

    def looks_junk(self, ins):
        if ins.mn in JUNK:
            return True
        if ins.mn.startswith('.') or ins.mn == '(bad)':
            return True
        if ins.ad16:
            return True
        if ins.mn == 'int' and ins.ops and ins.ops[0][2] not in PLAUSIBLE_INTS:
            return True
        return False

    def has_fixup_in(self, ins):
        for k in range(ins.size):
            if (ins.addr + k) in self.img.fixup_at:
                return True
        return False

    def merge(self, res):
        _, _, new, nfuncs, ntables, ncall = res
        self.insns.update(new)
        self.funcs |= nfuncs
        self.tables.update(ntables)
        self.call_tables.update(ncall)

    def run(self, extra_entries=(), noreturn=()):
        self.noreturn = set(noreturn)
        img = self.img
        seeds = [self.le.entry] + list(extra_entries)
        res = self.explore(seeds, speculative=False)
        self.merge(res)
        self.log(f'certain: {len(self.insns)} insns, {len(self.funcs)} funcs')

        # candidate code pointers from fixups
        cands = {}
        for f in self.le.fixups:
            if f.kind not in (6, 7) or not img.is_code(f.target):
                continue
            src_code = img.is_code(f.src)
            if src_code:
                ins = self.covering_insn(f.src)
                if ins is not None:
                    # fixup inside a known instruction: only immediates are code pointers
                    if not self.fixup_is_imm(ins, f.src):
                        continue
                elif self.in_data(f.src):
                    continue
            cands.setdefault(f.target, []).append((f.src, src_code))
        self.log(f'candidates: {len(cands)}')
        changed = True
        rounds = 0
        while changed:
            changed = False
            rounds += 1
            for t in sorted(cands):
                if t in self.funcs or t in self.rejected and self.rejected[t] == 'final':
                    continue
                if t in self.insns:
                    # already known instruction (mid-function pointer): make it an entry
                    self.funcs.add(t)
                    changed = True
                    continue
                if self.in_data(t):
                    self.rejected[t] = 'final'
                    continue
                # Pointers stored in data objects (vtables, callback tables)
                # are almost always code; only structural checks apply.
                from_data = any(not in_code for _, in_code in cands[t])
                res = self.explore([t], speculative=True, strict=not from_data)
                if res[0]:
                    self.merge(res)
                    changed = True
                    self.rejected.pop(t, None)
                else:
                    self.rejected[t] = res[1]
            # candidates fixups inside newly discovered code may now be classified
        self.log(f'after candidates ({rounds} rounds): {len(self.insns)} insns, {len(self.funcs)} funcs, '
                 f'{len(self.tables)} jump tables, {len(self.call_tables)} call tables, '
                 f'{len([r for r in self.rejected])} rejected')
        self.starts = sorted(self.insns)

    def covering_insn(self, a):
        for k in range(0, 16):
            p = self.insns.get(a - k)
            if p is not None and p.end > a:
                return p
        return None

    def fixup_is_imm(self, ins, src):
        """True if the fixup at src lies in an immediate operand of ins."""
        # immediates are encoded last; memory displacements before them.
        imms = [o for o in ins.ops if o[0] == 'imm']
        if not imms:
            return False
        return src + 4 == ins.end

    def coverage(self):
        res = []
        for o in self.img.code_objs:
            covered = bytearray(o.vsize)
            for a, i in self.insns.items():
                if o.base <= a < o.end:
                    for k in range(i.size):
                        if a - o.base + k < o.vsize:
                            covered[a - o.base + k] = 1
            for t, tg in list(self.tables.items()) + list(self.call_tables.items()):
                if o.base <= t < o.end:
                    for k in range(4 * len(tg)):
                        if t - o.base + k < o.vsize:
                            covered[t - o.base + k] = 2
            res.append((o, covered))
        return res


def reg32(r):
    m = {'al': 'eax', 'ah': 'eax', 'ax': 'eax', 'bl': 'ebx', 'bh': 'ebx', 'bx': 'ebx',
         'cl': 'ecx', 'ch': 'ecx', 'cx': 'ecx', 'dl': 'edx', 'dh': 'edx', 'dx': 'edx',
         'si': 'esi', 'di': 'edi', 'bp': 'ebp', 'sp': 'esp'}
    return m.get(r, r)
