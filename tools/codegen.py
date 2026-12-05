"""Translate analysed x86-32 functions into C.

Every guest function becomes `void f_XXXXXXXX(void)` operating on the
global CPU state from runtime/cpu.h. Control flow inside a function uses
labels and goto; calls use the guest stack for return addresses exactly
like the original code, so stack-based arguments keep working.
"""
from x86an import JCC, LOOPS

C, P, A, Z, S, O = 1, 2, 4, 8, 16, 32
ALL = 63
NONE = 0

REG32 = {'eax': 0, 'ecx': 1, 'edx': 2, 'ebx': 3, 'esp': 4, 'ebp': 5, 'esi': 6, 'edi': 7}
REG16 = {'ax': 0, 'cx': 1, 'dx': 2, 'bx': 3, 'sp': 4, 'bp': 5, 'si': 6, 'di': 7}
REG8L = {'al': 0, 'cl': 1, 'dl': 2, 'bl': 3}
REG8H = {'ah': 0, 'ch': 1, 'dh': 2, 'bh': 3}
SREG = {'es': 'SEG_ES', 'cs': 'SEG_CS', 'ss': 'SEG_SS', 'ds': 'SEG_DS', 'fs': 'SEG_FS', 'gs': 'SEG_GS'}
UT = {1: 'uint8_t', 2: 'uint16_t', 4: 'uint32_t', 8: 'uint64_t'}
ST_ = {1: 'int8_t', 2: 'int16_t', 4: 'int32_t', 8: 'int64_t'}
RDF = {1: 'RB', 2: 'RW', 4: 'RD', 8: 'RQ'}
WRF = {1: 'WB', 2: 'WW', 4: 'WD', 8: 'WQ'}
MASK = {1: '0xFFu', 2: '0xFFFFu', 4: '0xFFFFFFFFu'}

CONDS = {
    'o': (O, 'cpu.of'), 'no': (O, '!cpu.of'),
    'b': (C, 'cpu.cf'), 'ae': (C, '!cpu.cf'),
    'e': (Z, 'cpu.zf'), 'ne': (Z, '!cpu.zf'),
    'be': (C | Z, '(cpu.cf | cpu.zf)'), 'a': (C | Z, '!(cpu.cf | cpu.zf)'),
    's': (S, 'cpu.sf'), 'ns': (S, '!cpu.sf'),
    'p': (P, 'cpu.pf'), 'np': (P, '!cpu.pf'),
    'l': (S | O, '(cpu.sf != cpu.of)'), 'ge': (S | O, '(cpu.sf == cpu.of)'),
    'le': (Z | S | O, '(cpu.zf | (cpu.sf != cpu.of))'), 'g': (Z | S | O, '(!cpu.zf & (cpu.sf == cpu.of))'),
}

STRING_OPS = {'movsb', 'movsw', 'movsd', 'stosb', 'stosw', 'stosd', 'lodsb', 'lodsw', 'lodsd',
              'scasb', 'scasw', 'scasd', 'cmpsb', 'cmpsw', 'cmpsd'}
FPU_PREFIXES = {0x66, 0x67, 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0xf0, 0xf2, 0xf3, 0x9b}


def cond_of(mn):
    """Return condition suffix for jcc/setcc, or None."""
    if mn in JCC:
        return mn[1:]
    if mn.startswith('set') and mn[3:] in CONDS:
        return mn[3:]
    return None


def is_fpu(ins):
    b = ins.raw
    i = 0
    while i < len(b) and b[i] in FPU_PREFIXES:
        i += 1
    return i < len(b) and 0xD8 <= b[i] <= 0xDF


def flags_ud(ins):
    """(use, must-def) flag masks of one instruction (excluding control flow)."""
    mn = ins.mn
    if mn in ('add', 'sub', 'cmp', 'neg', 'xadd', 'cmpxchg', 'and', 'or', 'xor', 'test',
              'mul', 'imul', 'div', 'idiv', 'bsf', 'bsr', 'popfd', 'popf'):
        return NONE, ALL
    if mn in ('adc', 'sbb'):
        return C, ALL
    if mn in ('inc', 'dec'):
        return NONE, P | A | Z | S | O
    if mn in ('shl', 'sal', 'shr', 'sar', 'shld', 'shrd'):
        cnt = ins.ops[-1]
        if cnt[0] == 'imm':
            return (NONE, ALL) if (cnt[2] & 31) else (NONE, NONE)
        return NONE, NONE  # count may be zero: flags pass through, emitted conditionally
    if mn in ('rol', 'ror'):
        cnt = ins.ops[-1]
        if cnt[0] == 'imm':
            return (NONE, C | O) if (cnt[2] & 31) else (NONE, NONE)
        return NONE, NONE
    if mn in ('rcl', 'rcr'):
        return C | O, NONE   # helper reads/writes cpu.cf/of directly
    if mn in ('bt', 'bts', 'btr', 'btc'):
        return NONE, C
    c = cond_of(mn)
    if c is not None:
        return CONDS[c][0], NONE
    if mn in ('loope', 'loopz'):
        return Z, NONE
    if mn in ('loopne', 'loopnz'):
        return Z, NONE
    if mn in ('pushfd', 'pushf'):
        return ALL, NONE
    if mn == 'lahf':
        return C | P | A | Z | S, NONE
    if mn == 'sahf':
        return NONE, C | P | A | Z | S
    if mn in ('clc', 'stc'):
        return NONE, C
    if mn == 'cmc':
        return C, C
    if mn in ('scasb', 'scasw', 'scasd', 'cmpsb', 'cmpsw', 'cmpsd'):
        return (NONE, NONE) if ins.rep else (NONE, ALL)
    if mn in ('daa', 'das'):
        return C | A, ALL
    if mn in ('aaa', 'aas'):
        return A, ALL
    if mn in ('aam', 'aad'):
        return NONE, ALL
    if mn in ('lar', 'lsl', 'verr', 'verw', 'arpl'):
        return NONE, Z
    if mn == 'int':
        return NONE, C | Z
    if mn == 'into':
        return O, NONE
    if mn in ('fcomi', 'fcomip', 'fucomi', 'fucomip'):
        return NONE, ALL
    if mn in ('call', 'lcall'):
        return NONE, ALL
    return NONE, NONE


class Body:
    """One translated function: its instructions and intra-procedural edges."""

    def __init__(self, entry):
        self.entry = entry
        self.addrs = []          # sorted instruction addresses
        self.succ = {}           # addr -> list of internal successor addrs
        self.tail = {}           # addr -> list of (kind, target) external edges
        self.missing = set()     # fallthrough/jump targets with no decoded insn
        self.labels = set()
        # Watcom code keeps DS and SS flat. The few functions that reload them
        # (startup reading the PSP/environment, interrupt handlers) get
        # segment bases added to their implicit DS/SS accesses.
        self.seg_dynamic = set()


class Program:
    def __init__(self, an, noreturn=(), runtime_imm=None, mode16=False, prefix='f_'):
        self.an = an
        # mode16: real-mode code (Miles drivers). Every access adds its
        # segment base, the stack is SS:SP and indirect transfers go through
        # <prefix>dispatch instead of the game's function table.
        self.mode16 = mode16
        self.prefix = prefix
        # instruction address -> C variable that replaces its immediate
        self.runtime_imm = dict(runtime_imm or {})
        self.insns = an.insns
        self.entries = set(an.funcs)
        self.noreturn = set(noreturn)
        self.tables = dict(an.tables)
        self.retlive = {f: 0 for f in self.entries}
        self.bodies = {}

    def table_for(self, ins):
        op = ins.ops[0] if ins.ops else None
        if op is None or op[0] != 'mem':
            return None
        t = op[6]
        if t in self.tables:
            return self.tables[t]
        return None

    def raw_succs(self, ins):
        """Successor addresses of an instruction inside its function."""
        mn = ins.mn
        if mn == 'jmp':
            if ins.ops and ins.ops[0][0] == 'imm':
                return [ins.ops[0][2]]
            tb = self.table_for(ins)
            return list(dict.fromkeys(tb)) if tb else []
        if mn in JCC or mn in LOOPS:
            return [ins.ops[0][2], ins.end]
        if mn == 'call':
            if ins.ops and ins.ops[0][0] == 'imm' and ins.ops[0][2] in self.noreturn:
                return []
            return [ins.end]
        if mn in ('ret', 'retf', 'iretd', 'iret', 'ljmp', 'ud2'):
            return []
        return [ins.end]

    def build_body(self, F):
        b = Body(F)
        seen = set()
        work = [F]
        while work:
            a = work.pop()
            if a in seen:
                continue
            seen.add(a)
            ins = self.insns.get(a)
            if ins is None:
                b.missing.add(a)
                continue
            internal = []
            external = []
            for t in self.raw_succs(ins):
                if t not in self.insns:
                    b.missing.add(t)
                    internal.append(t)
                    continue
                if t == F:
                    internal.append(t)
                elif t in self.entries:
                    if t < ins.addr and t > F:
                        internal.append(t)
                    else:
                        external.append(t)
                else:
                    internal.append(t)
            b.succ[a] = internal
            b.tail[a] = external
            for t in internal:
                if t not in seen and t in self.insns:
                    work.append(t)
        b.addrs = sorted(x for x in seen if x in self.insns)
        if self.mode16:
            b.seg_dynamic = {'es', 'cs', 'ss', 'ds', 'fs', 'gs'}
        for a in b.addrs:
            ins = self.insns[a]
            if ins.mn in ('lds', 'lss'):
                b.seg_dynamic.add('ds' if ins.mn == 'lds' else 'ss')
            elif ins.mn in ('mov', 'pop') and ins.ops and ins.ops[0][0] == 'reg' \
                    and ins.ops[0][2] in ('ds', 'ss'):
                b.seg_dynamic.add(ins.ops[0][2])
        return b

    def liveness(self, b):
        """Per-instruction live-out flag masks; also returns call/tail needs."""
        insns = self.insns
        F = b.entry
        use = {}
        dfn = {}
        extra = {}
        for a in b.addrs:
            ins = insns[a]
            u, d = flags_ud(ins)
            mn = ins.mn
            e = 0
            if mn in ('ret', 'retf'):
                e = self.retlive[F]
            elif mn in ('iretd', 'iret'):
                e = 0
            use[a] = u
            dfn[a] = d
            extra[a] = e
        live_in = {a: 0 for a in b.addrs}
        live_out = {a: 0 for a in b.addrs}
        order = list(reversed(b.addrs))
        changed = True
        while changed:
            changed = False
            for a in order:
                o = extra[a]
                for s in b.succ[a]:
                    if s in live_in:
                        o |= live_in[s]
                i = use[a] | (o & ~dfn[a])
                if o != live_out[a] or i != live_in[a]:
                    live_out[a] = o
                    live_in[a] = i
                    changed = True
        return live_out

    def solve(self, log=print):
        for F in self.entries:
            self.bodies[F] = self.build_body(F)
        indirect_need = 0
        for it in range(50):
            changed = False
            new_ind = indirect_need
            for F in sorted(self.entries):
                b = self.bodies[F]
                lo = self.liveness(b)
                b.live_out = lo
                rl = self.retlive[F]
                for a in b.addrs:
                    ins = self.insns[a]
                    if ins.mn == 'call':
                        need = lo[a]
                        if ins.ops and ins.ops[0][0] == 'imm':
                            t = ins.ops[0][2]
                            if t in self.retlive and (self.retlive[t] | need) != self.retlive[t]:
                                self.retlive[t] |= need
                                changed = True
                        else:
                            new_ind |= need
                    for t in b.tail.get(a, []):
                        if t in self.retlive and (self.retlive[t] | rl) != self.retlive[t]:
                            self.retlive[t] |= rl
                            changed = True
                    if ins.mn == 'jmp' and ins.ops and ins.ops[0][0] != 'imm' and not self.table_for(ins):
                        new_ind |= rl
            if new_ind != indirect_need:
                indirect_need = new_ind
                for F in self.entries:
                    self.retlive[F] |= indirect_need
                changed = True
            if not changed:
                log(f'flag liveness converged after {it + 1} iterations '
                    f'(indirect-return flags {indirect_need:#x}, '
                    f'{sum(1 for v in self.retlive.values() if v)} functions return flags)')
                return
        log('warning: flag liveness did not converge')


class FuncEmitter:
    def __init__(self, prog, body):
        self.prog = prog
        self.b = body
        m16 = prog.mode16
        self.segload = 'rm_load_seg' if m16 else 'rt_load_seg'
        self.pushp = 'RPUSH' if m16 else 'PUSH'      # stack helpers
        self.popp = 'RPOP' if m16 else 'POP'
        self.F = body.entry
        self.out = []
        self.tmp = 0

    @staticmethod
    def reg(name):
        if name in REG32:
            return ('EAX', 'ECX', 'EDX', 'EBX', 'ESP', 'EBP', 'ESI', 'EDI')[REG32[name]]
        if name in REG16:
            return name.upper()
        if name in REG8L or name in REG8H:
            return name.upper()
        if name in SREG:
            return f'cpu.sreg[{SREG[name]}]'
        raise ValueError(f'unknown register {name}')

    def ea(self, op, ins, seg_default=None, no_seg=False):
        _, size, seg, base, index, scale, disp = op
        parts = []
        if base:
            parts.append(self.reg(base))
        if index:
            r = self.reg(index)
            parts.append(f'{r} * {scale}' if scale != 1 else r)
        if disp or not parts:
            if disp >= 0xFFFF0000 and parts:
                parts.append(f'- {(-disp) & 0xFFFFFFFF:#x}')
            else:
                parts.append(f'{disp:#x}')
        e = ' + '.join(parts).replace('+ -', '-')
        if ins.ad16:
            e = f'(uint16_t)({e})'
        if no_seg:
            return f'(uint32_t)({e})'
        seg = seg or seg_default
        if seg is None:
            seg = 'ss' if base in ('esp', 'ebp', 'sp', 'bp') else 'ds'
        if seg in ('es', 'fs', 'gs') or seg in self.b.seg_dynamic:
            return f'(uint32_t)({e} + cpu.sbase[{SREG[seg]}])'
        return f'(uint32_t)({e})'

    def src_base(self, ins):
        """Segment base for DS:ESI-style implicit sources (string ops, xlat)."""
        seg = ins.segovr or 'ds'
        if seg in ('es', 'fs', 'gs') or seg in self.b.seg_dynamic:
            return f'cpu.sbase[{SREG[seg]}]'
        return '0'

    def rd(self, op, ins, size=None):
        k = op[0]
        size = size or op[1]
        if k == 'reg':
            return self.reg(op[2])
        if k == 'imm':
            var = self.prog.runtime_imm.get(ins.addr)
            if var:
                return f'({UT[size]}){var}'
            v = op[2]
            if size == 1:
                v &= 0xFF
            elif size == 2:
                v &= 0xFFFF
            return f'{v:#x}u'
        if k == 'mem':
            return f'{RDF[size]}({self.ea(op, ins)})'
        raise ValueError(f'bad operand {op}')

    def wr(self, op, ins, val, size=None):
        k = op[0]
        size = size or op[1]
        if k == 'reg':
            if op[2] in SREG:
                return f'{self.segload}({SREG[op[2]]}, (uint16_t)({val}));'
            return f'{self.reg(op[2])} = {val};'
        if k == 'mem':
            return f'{WRF[size]}({self.ea(op, ins)}, {val});'
        raise ValueError(f'bad dest operand {op}')

    def emit(self, line):
        self.out.append('    ' + line)

    def szp(self, r, bits, need):
        o = []
        if need & Z:
            o.append(f'cpu.zf = {r} == 0;')
        if need & S:
            o.append(f'cpu.sf = ({r} >> {bits - 1}) & 1;')
        if need & P:
            o.append(f'cpu.pf = PARITY({r});')
        return o

    def label(self, a):
        self.b.labels.add(a)
        return f'L_{a:08x}'

    def fn(self, t):
        return f'{self.prog.prefix}{t:08x}' if not self.prog.mode16 else f'{self.prog.prefix}{t:04x}'

    def goto(self, ins, t):
        """Statement transferring control to t (internal goto or tail call)."""
        if t in self.b.tail.get(ins.addr, []):
            return f'{{ {self.fn(t)}(); return; }}'
        if t in self.b.missing:
            return f'{{ rt_fallthrough({t:#x}u); return; }}'
        lab = self.label(t)
        if t <= ins.addr:
            return f'{{ IRQ_CHECK(); goto {lab}; }}'
        return f'goto {lab};'

    def generate(self):
        b = self.b
        insns = self.prog.insns
        body = []
        addrs = b.addrs
        for k, a in enumerate(addrs):
            ins = insns[a]
            self.out = []
            live = b.live_out.get(a, ALL)
            try:
                self.insn(ins, live)
            except NotImplementedError as e:
                self.out = [f'    rt_unimpl({a:#x}u, "{ins.text} ({e})"); return;']
            nxt = addrs[k + 1] if k + 1 < len(addrs) else None
            # fallthrough into a non-adjacent block
            if self.falls_through(ins) and ins.end != nxt:
                self.emit(self.goto(ins, ins.end))
            body.append((a, ins, self.out))
        # The game's functions are defined as f_X_orig; f_X is a weak alias
        # (on macOS a weak wrapper, see GAME_FN in funcs.h) that a mod can
        # replace (runtime/mod.h).
        name = self.fn(self.F) + ('' if self.prog.mode16 else '_orig')
        lines = [f'void {name}(void)', '{']
        if self.F not in b.labels:
            b.labels.add(self.F)
        # Blocks are emitted in address order; code shared with an earlier
        # function (e.g. a common epilogue) can sit below the entry.
        if addrs and addrs[0] != self.F:
            lines.append(f'    goto L_{self.F:08x};')
        for a, ins, out in body:
            if a in b.labels or a == self.F:
                lines.append(f'L_{a:08x}:;')
            lines.append(f'    /* {a:08x}: {ins.text} */')
            lines.extend(out)
        lines.append('}')
        return '\n'.join(lines)

    def falls_through(self, ins):
        mn = ins.mn
        if mn in ('jmp', 'ret', 'retf', 'iretd', 'iret', 'ljmp', 'ud2'):
            return False
        if mn == 'call' and ins.ops and ins.ops[0][0] == 'imm' and ins.ops[0][2] in self.prog.noreturn:
            return False
        return True

    def insn(self, ins, live):
        mn = ins.mn
        if is_fpu(ins):
            return self.fpu(ins)
        u, d = flags_ud(ins)
        need = d & live
        h = getattr(self, 'i_' + mn, None)
        if h is not None:
            return h(ins, need, live)
        c = cond_of(mn)
        if c is not None and mn.startswith('j'):
            return self.jcc(ins, c)
        if c is not None:
            return self.emit(self.wr(ins.ops[0], ins, f'(uint8_t)({CONDS[c][1]} ? 1 : 0)'))
        if mn in STRING_OPS:
            return self.string(ins)
        raise NotImplementedError('unsupported')

    def i_mov(self, ins, need, live):
        dst, src = ins.ops
        if dst[0] == 'reg' and dst[2] in SREG:
            return self.emit(f'{self.segload}({SREG[dst[2]]}, (uint16_t)({self.rd(src, ins, 2)}));')
        if src[0] == 'reg' and src[2] in SREG:
            v = f'cpu.sreg[{SREG[src[2]]}]'
            return self.emit(self.wr(dst, ins, v, dst[1]))
        if dst[0] == 'reg' and (dst[2].startswith('cr') or dst[2].startswith('dr')):
            return self.emit(f'rt_special({ins.addr:#x}u, "{ins.text}", 0);')
        if src[0] == 'reg' and (src[2].startswith('cr') or src[2].startswith('dr')):
            return self.emit(self.wr(dst, ins, f'rt_special({ins.addr:#x}u, "{ins.text}", 0)'))
        self.emit(self.wr(dst, ins, self.rd(src, ins, dst[1])))

    def i_movzx(self, ins, need, live):
        dst, src = ins.ops
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]}){self.rd(src, ins)}'))

    def i_movsx(self, ins, need, live):
        dst, src = ins.ops
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]})({ST_[dst[1]]})({ST_[src[1]]}){self.rd(src, ins)}'))

    def i_lea(self, ins, need, live):
        dst, src = ins.ops
        e = self.ea(src, ins, no_seg=True)
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]}){e}'))

    def i_xchg(self, ins, need, live):
        a, b = ins.ops
        t = UT[a[1]]
        self.emit(f'{{ {t} _a = {self.rd(a, ins)}, _b = {self.rd(b, ins)};')
        self.emit('  ' + self.wr(a, ins, '_b'))
        self.emit('  ' + self.wr(b, ins, '_a') + ' }')

    def i_bswap(self, ins, need, live):
        r = self.reg(ins.ops[0][2])
        self.emit(f'{r} = __builtin_bswap32({r});')

    def i_cbw(self, ins, need, live):
        self.emit('AX = (uint16_t)(int16_t)(int8_t)AL;')

    def i_cwde(self, ins, need, live):
        self.emit('EAX = (uint32_t)(int32_t)(int16_t)AX;')

    def i_cwd(self, ins, need, live):
        self.emit('DX = (AX & 0x8000) ? 0xFFFF : 0;')

    def i_cdq(self, ins, need, live):
        self.emit('EDX = (uint32_t)((int32_t)EAX >> 31);')

    def i_nop(self, ins, need, live):
        pass

    def i_wait(self, ins, need, live):
        pass

    i_fwait = i_wait
    i_fnop = i_wait

    def i_xlatb(self, ins, need, live):
        bx = '(uint16_t)(BX + AL)' if ins.ad16 else '(EBX + AL)'
        self.emit(f'AL = RB((uint32_t)({bx} + {self.src_base(ins)}));')

    def i_push(self, ins, need, live):
        op = ins.ops[0]
        P = self.pushp
        if op[0] == 'imm':
            size = 2 if ins.op16 else 4
        elif op[0] == 'reg' and op[2] in SREG:
            size = 2 if ins.op16 else 4
            self.emit(f'{P}{size * 8}(cpu.sreg[{SREG[op[2]]}]);')
            return
        else:
            size = op[1]
        v = self.rd(op, ins, size)
        if 'SP' in v:
            self.emit(f'{{ {UT[size]} _v = {v}; {P}{size * 8}(_v); }}')
        else:
            self.emit(f'{P}{size * 8}({v});')

    def i_pop(self, ins, need, live):
        op = ins.ops[0]
        Q = self.popp
        if op[0] == 'reg' and op[2] in SREG:
            size = 2 if ins.op16 else 4
            self.emit(f'{self.segload}({SREG[op[2]]}, (uint16_t){Q}{size * 8}());')
            return
        size = op[1]
        if op[0] == 'reg':
            self.emit(f'{{ {UT[size]} _v = {Q}{size * 8}(); {self.reg(op[2])} = _v; }}')
        else:
            self.emit(f'{{ {UT[size]} _v = {Q}{size * 8}(); {self.wr(op, ins, "_v", size)} }}')

    def i_pushal(self, ins, need, live):
        P = self.pushp
        if ins.op16:
            self.emit(f'{{ uint16_t _t = SP; {P}16(AX); {P}16(CX); {P}16(DX); {P}16(BX); '
                      f'{P}16(_t); {P}16(BP); {P}16(SI); {P}16(DI); }}')
        else:
            self.emit(f'{{ uint32_t _t = ESP; {P}32(EAX); {P}32(ECX); {P}32(EDX); {P}32(EBX); '
                      f'{P}32(_t); {P}32(EBP); {P}32(ESI); {P}32(EDI); }}')

    i_pushad = i_pushal
    i_pushaw = i_pushal

    def i_popal(self, ins, need, live):
        Q = self.popp
        if ins.op16:
            self.emit(f'DI = {Q}16(); SI = {Q}16(); BP = {Q}16(); SP += 2; '
                      f'BX = {Q}16(); DX = {Q}16(); CX = {Q}16(); AX = {Q}16();')
        else:
            self.emit(f'EDI = {Q}32(); ESI = {Q}32(); EBP = {Q}32(); ESP += 4; '
                      f'EBX = {Q}32(); EDX = {Q}32(); ECX = {Q}32(); EAX = {Q}32();')

    i_popad = i_popal
    i_popaw = i_popal

    def i_pushfd(self, ins, need, live):
        if ins.op16:
            self.emit(f'{self.pushp}16((uint16_t)GET_EFLAGS());')
        else:
            self.emit(f'{self.pushp}32(GET_EFLAGS());')

    i_pushf = i_pushfd

    def i_popfd(self, ins, need, live):
        if ins.op16:
            self.emit(f'SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | {self.popp}16());')
        else:
            self.emit(f'SET_EFLAGS({self.popp}32());')

    i_popf = i_popfd

    def i_enter(self, ins, need, live):
        size = ins.ops[0][2] & 0xFFFF
        level = ins.ops[1][2] & 31
        if self.prog.mode16:
            if level:
                raise NotImplementedError('16-bit enter with nesting')
            self.emit(f'RPUSH16(BP); BP = SP; SP -= {size:#x};')
            return
        if level == 0:
            self.emit(f'PUSH32(EBP); EBP = ESP; ESP -= {size:#x};')
        else:
            self.emit(f'{{ PUSH32(EBP); uint32_t _f = ESP;')
            for i in range(1, level):
                self.emit(f'  PUSH32(RD(EBP - {4 * i}));')
            self.emit(f'  PUSH32(_f); EBP = _f; ESP -= {size:#x}; }}')

    def i_leave(self, ins, need, live):
        if ins.op16:
            self.emit(f'SP = BP; BP = {self.popp}16();')
        else:
            self.emit(f'ESP = EBP; EBP = {self.popp}32();')

    def arith(self, ins, need, kind, write=True):
        dst, src = ins.ops[0], ins.ops[1]
        size = dst[1]
        bits = size * 8
        t = UT[size]
        a = self.rd(dst, ins)
        bv = self.rd(src, ins, size)
        s = [f'{{ {t} _a = {a}, _b = {bv};']
        if kind == 'add':
            s.append(f'{t} _r = ({t})(_a + _b);')
            if need & C:
                s.append('cpu.cf = _r < _a;')
            if need & O:
                s.append(f'cpu.of = (((_a ^ _r) & (_b ^ _r)) >> {bits - 1}) & 1;')
        elif kind == 'adc':
            s.append(f'uint64_t _t = (uint64_t)_a + _b + cpu.cf; {t} _r = ({t})_t;')
            if need & C:
                s.append(f'cpu.cf = (_t >> {bits}) & 1;')
            if need & O:
                s.append(f'cpu.of = (((_a ^ _r) & (_b ^ _r)) >> {bits - 1}) & 1;')
        elif kind == 'sub':
            s.append(f'{t} _r = ({t})(_a - _b);')
            if need & C:
                s.append('cpu.cf = _a < _b;')
            if need & O:
                s.append(f'cpu.of = (((_a ^ _b) & (_a ^ _r)) >> {bits - 1}) & 1;')
        elif kind == 'sbb':
            s.append(f'uint32_t _c = cpu.cf; {t} _r = ({t})(_a - _b - _c);')
            if need & C:
                s.append('cpu.cf = (uint64_t)_a < (uint64_t)_b + _c;')
            if need & O:
                s.append(f'cpu.of = (((_a ^ _b) & (_a ^ _r)) >> {bits - 1}) & 1;')
        else:  # logic
            op = {'and': '&', 'or': '|', 'xor': '^'}[kind]
            s.append(f'{t} _r = _a {op} _b;')
            if need & C:
                s.append('cpu.cf = 0;')
            if need & O:
                s.append('cpu.of = 0;')
            if need & A:
                s.append('cpu.af = 0;')
        if kind in ('add', 'adc', 'sub', 'sbb') and need & A:
            s.append('cpu.af = ((_a ^ _b ^ _r) >> 4) & 1;')
        s += self.szp('_r', bits, need)
        if write:
            s.append(self.wr(dst, ins, '_r'))
        s.append('}')
        self.emit(' '.join(s))

    def i_add(self, ins, need, live):
        dst, src = ins.ops
        if not need and dst[0] == 'reg':
            r = self.reg(dst[2])
            return self.emit(f'{r} = ({UT[dst[1]]})({r} + {self.rd(src, ins, dst[1])});')
        self.arith(ins, need, 'add')

    def i_sub(self, ins, need, live):
        dst, src = ins.ops
        if not need and dst[0] == 'reg':
            r = self.reg(dst[2])
            return self.emit(f'{r} = ({UT[dst[1]]})({r} - {self.rd(src, ins, dst[1])});')
        self.arith(ins, need, 'sub')

    def i_adc(self, ins, need, live):
        self.arith(ins, need, 'adc')

    def i_sbb(self, ins, need, live):
        self.arith(ins, need, 'sbb')

    def i_cmp(self, ins, need, live):
        if need:
            self.arith(ins, need, 'sub', write=False)

    def i_and(self, ins, need, live):
        self.arith(ins, need, 'and')

    def i_or(self, ins, need, live):
        self.arith(ins, need, 'or')

    def i_xor(self, ins, need, live):
        dst, src = ins.ops
        if dst == src and dst[0] == 'reg':
            s = [self.wr(dst, ins, '0')]
            if need & C:
                s.append('cpu.cf = 0;')
            if need & O:
                s.append('cpu.of = 0;')
            if need & A:
                s.append('cpu.af = 0;')
            if need & Z:
                s.append('cpu.zf = 1;')
            if need & S:
                s.append('cpu.sf = 0;')
            if need & P:
                s.append('cpu.pf = 1;')
            return self.emit(' '.join(s))
        self.arith(ins, need, 'xor')

    def i_test(self, ins, need, live):
        if need:
            self.arith(ins, need, 'and', write=False)

    def incdec(self, ins, need, delta):
        dst = ins.ops[0]
        size = dst[1]
        bits = size * 8
        t = UT[size]
        s = [f'{{ {t} _a = {self.rd(dst, ins)}; {t} _r = ({t})(_a {delta} 1);']
        if need & O:
            sign = 1 << (bits - 1)
            if delta == '+':
                s.append(f'cpu.of = _r == {sign:#x}u;')
            else:
                s.append(f'cpu.of = _a == {sign:#x}u;')
        if need & A:
            s.append('cpu.af = ((_a ^ 1 ^ _r) >> 4) & 1;')
        s += self.szp('_r', bits, need)
        s.append(self.wr(dst, ins, '_r') + ' }')
        self.emit(' '.join(s))

    def i_inc(self, ins, need, live):
        self.incdec(ins, need, '+')

    def i_dec(self, ins, need, live):
        self.incdec(ins, need, '-')

    def i_neg(self, ins, need, live):
        dst = ins.ops[0]
        size = dst[1]
        bits = size * 8
        t = UT[size]
        s = [f'{{ {t} _a = {self.rd(dst, ins)}; {t} _r = ({t})(0 - _a);']
        if need & C:
            s.append('cpu.cf = _a != 0;')
        if need & O:
            s.append(f'cpu.of = _a == {1 << (bits - 1):#x}u;')
        if need & A:
            s.append('cpu.af = ((_a ^ _r) >> 4) & 1;')
        s += self.szp('_r', bits, need)
        s.append(self.wr(dst, ins, '_r') + ' }')
        self.emit(' '.join(s))

    def i_not(self, ins, need, live):
        dst = ins.ops[0]
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]})~{self.rd(dst, ins)}'))

    def shift(self, ins, need, live, kind):
        dst = ins.ops[0]
        cnt = ins.ops[1] if len(ins.ops) > 1 else ('imm', 1, 1)
        size = dst[1]
        bits = size * 8
        t = UT[size]
        st = ST_[size]
        const = cnt[0] == 'imm'
        if const:
            c = cnt[2] & 31
            if c == 0:
                return
            cexpr = str(c)
            flags = need
        else:
            cexpr = '_c'
            flags = live & ALL  # count may be 0: keep old flags, so compute all live ones
        s = []
        if not const:
            s.append(f'{{ uint32_t _c = {self.rd(cnt, ins)} & 31; if (_c) {{')
        else:
            s.append('{')
        s.append(f'{t} _a = {self.rd(dst, ins)}; {t} _r;')
        if kind == 'shl':
            s.append(f'uint64_t _t = (uint64_t)_a << {cexpr}; _r = ({t})_t;')
            if flags & C:
                s.append(f'cpu.cf = (_t >> {bits}) & 1;')
            if flags & O:
                s.append(f'cpu.of = ((_r >> {bits - 1}) & 1) ^ ((_t >> {bits}) & 1);')
        elif kind == 'shr':
            s.append(f'_r = ({t})((uint32_t)_a >> {cexpr});')
            if flags & C:
                s.append(f'cpu.cf = ((uint32_t)_a >> ({cexpr} - 1)) & 1;')
            if flags & O:
                s.append(f'cpu.of = (_a >> {bits - 1}) & 1;')
        elif kind == 'sar':
            s.append(f'int32_t _s = ({st})_a; _r = ({t})(_s >> {cexpr});')
            if flags & C:
                s.append(f'cpu.cf = (_s >> ({cexpr} - 1)) & 1;')
            if flags & O:
                s.append('cpu.of = 0;')
        elif kind in ('rol', 'ror'):
            s.append(f'uint32_t _k = {cexpr} % {bits};')
            if kind == 'rol':
                s.append(f'_r = ({t})((_a << _k) | ((uint32_t)_a >> (({bits} - _k) % {bits})));')
                if flags & C:
                    s.append('cpu.cf = _r & 1;')
                if flags & O:
                    s.append(f'cpu.of = ((_r >> {bits - 1}) ^ _r) & 1;')
            else:
                s.append(f'_r = ({t})(((uint32_t)_a >> _k) | (_a << (({bits} - _k) % {bits})));')
                if flags & C:
                    s.append(f'cpu.cf = (_r >> {bits - 1}) & 1;')
                if flags & O:
                    s.append(f'cpu.of = ((_r >> {bits - 1}) ^ (_r >> {bits - 2})) & 1;')
            flags &= C | O
        if kind in ('shl', 'shr', 'sar'):
            s += self.szp('_r', bits, flags)
            if flags & A:
                s.append('cpu.af = 0;')
        s.append(self.wr(dst, ins, '_r'))
        s.append('}}' if not const else '}')
        self.emit(' '.join(s))

    def i_shl(self, ins, need, live):
        self.shift(ins, need, live, 'shl')

    i_sal = i_shl

    def i_shr(self, ins, need, live):
        self.shift(ins, need, live, 'shr')

    def i_sar(self, ins, need, live):
        self.shift(ins, need, live, 'sar')

    def i_rol(self, ins, need, live):
        self.shift(ins, need, live, 'rol')

    def i_ror(self, ins, need, live):
        self.shift(ins, need, live, 'ror')

    def i_rcl(self, ins, need, live):
        dst = ins.ops[0]
        cnt = ins.ops[1] if len(ins.ops) > 1 else ('imm', 1, 1)
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]})RCL({self.rd(dst, ins)}, {self.rd(cnt, ins)}, {dst[1] * 8})'))

    def i_rcr(self, ins, need, live):
        dst = ins.ops[0]
        cnt = ins.ops[1] if len(ins.ops) > 1 else ('imm', 1, 1)
        self.emit(self.wr(dst, ins, f'({UT[dst[1]]})RCR({self.rd(dst, ins)}, {self.rd(cnt, ins)}, {dst[1] * 8})'))

    def shxd(self, ins, need, live, left):
        dst, src, cnt = ins.ops
        size = dst[1]
        bits = size * 8
        t = UT[size]
        const = cnt[0] == 'imm'
        flags = need if const else live & ALL
        cx = f'({self.rd(cnt, ins)} & 31)'
        s = [f'{{ uint32_t _c = {cx}; if (_c) {{ {t} _a = {self.rd(dst, ins)}, _b = {self.rd(src, ins)}; {t} _r;']
        if bits == 32:
            if left:
                s.append('uint64_t _t = ((uint64_t)_a << 32 | _b) << _c; _r = (uint32_t)(_t >> 32);')
                if flags & C:
                    s.append('cpu.cf = (_a >> (32 - _c)) & 1;')
            else:
                s.append('uint64_t _t = ((uint64_t)_b << 32 | _a) >> _c; _r = (uint32_t)_t;')
                if flags & C:
                    s.append('cpu.cf = (_a >> (_c - 1)) & 1;')
        else:
            if left:
                s.append('uint64_t _t = (((uint64_t)_a << 16 | _b) << _c); _r = (uint16_t)(_t >> 16);')
                if flags & C:
                    s.append('cpu.cf = (_t >> 32) & 1;')
            else:
                s.append('uint64_t _t = (((uint64_t)_b << 16 | _a) >> _c); _r = (uint16_t)_t;')
                if flags & C:
                    s.append('cpu.cf = (((uint64_t)_b << 16 | _a) >> (_c - 1)) & 1;')
        if flags & O:
            s.append(f'cpu.of = ((_r ^ _a) >> {bits - 1}) & 1;')
        s += self.szp('_r', bits, flags)
        s.append(self.wr(dst, ins, '_r'))
        s.append('}}')
        self.emit(' '.join(s))

    def i_shld(self, ins, need, live):
        self.shxd(ins, need, live, True)

    def i_shrd(self, ins, need, live):
        self.shxd(ins, need, live, False)

    def i_mul(self, ins, need, live):
        src = ins.ops[0]
        size = src[1]
        v = self.rd(src, ins)
        if size == 1:
            self.emit(f'{{ uint16_t _t = (uint16_t)(AL * {v}); AX = _t; cpu.cf = cpu.of = (_t >> 8) != 0; }}')
        elif size == 2:
            self.emit(f'{{ uint32_t _t = (uint32_t)AX * {v}; AX = (uint16_t)_t; DX = (uint16_t)(_t >> 16); '
                      f'cpu.cf = cpu.of = (_t >> 16) != 0; }}')
        else:
            self.emit(f'{{ uint64_t _t = (uint64_t)EAX * {v}; EAX = (uint32_t)_t; EDX = (uint32_t)(_t >> 32); '
                      f'cpu.cf = cpu.of = EDX != 0; }}')
        if need & (Z | S | P):
            r = {1: 'AL', 2: 'AX', 4: 'EAX'}[size]
            self.emit(' '.join(self.szp(r, size * 8, need)))

    def i_imul(self, ins, need, live):
        ops = ins.ops
        if len(ops) == 1:
            src = ops[0]
            size = src[1]
            v = self.rd(src, ins)
            if size == 1:
                self.emit(f'{{ int16_t _t = (int16_t)((int8_t)AL * (int8_t){v}); AX = (uint16_t)_t; '
                          f'cpu.cf = cpu.of = _t != (int8_t)_t; }}')
            elif size == 2:
                self.emit(f'{{ int32_t _t = (int32_t)(int16_t)AX * (int16_t){v}; AX = (uint16_t)_t; '
                          f'DX = (uint16_t)(_t >> 16); cpu.cf = cpu.of = _t != (int16_t)_t; }}')
            else:
                self.emit(f'{{ int64_t _t = (int64_t)(int32_t)EAX * (int32_t){v}; EAX = (uint32_t)_t; '
                          f'EDX = (uint32_t)((uint64_t)_t >> 32); cpu.cf = cpu.of = _t != (int32_t)_t; }}')
            return
        if len(ops) == 2:
            dst, a, b = ops[0], ops[0], ops[1]
        else:
            dst, a, b = ops
        size = dst[1]
        st = ST_[size]
        self.emit(f'{{ int64_t _t = (int64_t)({st}){self.rd(a, ins)} * ({st}){self.rd(b, ins, size)}; '
                  f'{self.wr(dst, ins, f"({UT[size]})_t")} cpu.cf = cpu.of = _t != ({st})_t; }}')
        if need & (Z | S | P):
            self.emit(' '.join(self.szp(self.rd(dst, ins), size * 8, need)))

    def i_div(self, ins, need, live):
        src = ins.ops[0]
        size = src[1]
        v = self.rd(src, ins)
        a = ins.addr
        if size == 1:
            self.emit(f'{{ uint8_t _d = {v}; uint16_t _n = AX; if (!_d || _n / _d > 0xFF) rt_div0({a:#x}u); '
                      f'else {{ AL = (uint8_t)(_n / _d); AH = (uint8_t)(_n % _d); }} }}')
        elif size == 2:
            self.emit(f'{{ uint16_t _d = {v}; uint32_t _n = ((uint32_t)DX << 16) | AX; '
                      f'if (!_d || _n / _d > 0xFFFF) rt_div0({a:#x}u); '
                      f'else {{ AX = (uint16_t)(_n / _d); DX = (uint16_t)(_n % _d); }} }}')
        else:
            self.emit(f'{{ uint32_t _d = {v}; uint64_t _n = ((uint64_t)EDX << 32) | EAX; '
                      f'if (!_d || _n / _d > 0xFFFFFFFFull) rt_div0({a:#x}u); '
                      f'else {{ EAX = (uint32_t)(_n / _d); EDX = (uint32_t)(_n % _d); }} }}')

    def i_idiv(self, ins, need, live):
        src = ins.ops[0]
        size = src[1]
        v = self.rd(src, ins)
        a = ins.addr
        if size == 1:
            self.emit(f'{{ int8_t _d = (int8_t){v}; int16_t _n = (int16_t)AX; '
                      f'if (!_d) rt_div0({a:#x}u); else {{ int32_t _q = _n / _d; '
                      f'if (_q != (int8_t)_q) rt_div0({a:#x}u); else {{ AL = (uint8_t)_q; AH = (uint8_t)(_n % _d); }} }} }}')
        elif size == 2:
            self.emit(f'{{ int16_t _d = (int16_t){v}; int32_t _n = (int32_t)(((uint32_t)DX << 16) | AX); '
                      f'if (!_d) rt_div0({a:#x}u); else {{ int64_t _q = (int64_t)_n / _d; '
                      f'if (_q != (int16_t)_q) rt_div0({a:#x}u); else {{ AX = (uint16_t)_q; DX = (uint16_t)(_n % _d); }} }} }}')
        else:
            self.emit(f'{{ int32_t _d = (int32_t){v}; int64_t _n = (int64_t)(((uint64_t)EDX << 32) | EAX); '
                      f'if (!_d) rt_div0({a:#x}u); else {{ int64_t _q = _n / _d; '
                      f'if (_q != (int32_t)_q) rt_div0({a:#x}u); else {{ EAX = (uint32_t)_q; EDX = (uint32_t)(_n % _d); }} }} }}')

    def bt(self, ins, need, live, op):
        dst, src = ins.ops
        size = dst[1]
        bits = size * 8
        t = UT[size]
        if dst[0] == 'mem' and src[0] == 'reg':
            ea = self.ea(dst, ins)
            s = [f'{{ int32_t _o = ({ST_[size]}){self.rd(src, ins)}; '
                 f'uint32_t _p = {ea} + (uint32_t)((_o >> {3 + (bits.bit_length() - 4)}) * {size}); '
                 f'uint32_t _k = (uint32_t)_o & {bits - 1}; {t} _v = {RDF[size]}(_p);']
            wr = f'{WRF[size]}(_p, _v);'
        else:
            s = [f'{{ uint32_t _k = {self.rd(src, ins)} & {bits - 1}; {t} _v = {self.rd(dst, ins)};']
            wr = self.wr(dst, ins, '_v')
        s.append('cpu.cf = (_v >> _k) & 1;')
        if op == 'bts':
            s.append(f'_v |= ({t})(1u << _k); {wr}')
        elif op == 'btr':
            s.append(f'_v &= ({t})~(1u << _k); {wr}')
        elif op == 'btc':
            s.append(f'_v ^= ({t})(1u << _k); {wr}')
        s.append('}')
        self.emit(' '.join(s))

    def i_bt(self, ins, need, live):
        self.bt(ins, need, live, 'bt')

    def i_bts(self, ins, need, live):
        self.bt(ins, need, live, 'bts')

    def i_btr(self, ins, need, live):
        self.bt(ins, need, live, 'btr')

    def i_btc(self, ins, need, live):
        self.bt(ins, need, live, 'btc')

    def i_bsf(self, ins, need, live):
        dst, src = ins.ops
        self.emit(f'{{ uint32_t _v = {self.rd(src, ins)}; cpu.zf = _v == 0; '
                  f'if (_v) {self.wr(dst, ins, f"({UT[dst[1]]})__builtin_ctz(_v)")} }}')

    def i_bsr(self, ins, need, live):
        dst, src = ins.ops
        self.emit(f'{{ uint32_t _v = {self.rd(src, ins)}; cpu.zf = _v == 0; '
                  f'if (_v) {self.wr(dst, ins, f"({UT[dst[1]]})(31 - __builtin_clz(_v))")} }}')

    def i_xadd(self, ins, need, live):
        dst, src = ins.ops
        size = dst[1]
        t = UT[size]
        s = [f'{{ {t} _a = {self.rd(dst, ins)}, _b = {self.rd(src, ins)}; {t} _r = ({t})(_a + _b);']
        if need & C:
            s.append('cpu.cf = _r < _a;')
        if need & O:
            s.append(f'cpu.of = (((_a ^ _r) & (_b ^ _r)) >> {size * 8 - 1}) & 1;')
        if need & A:
            s.append('cpu.af = ((_a ^ _b ^ _r) >> 4) & 1;')
        s += self.szp('_r', size * 8, need)
        s.append(self.wr(src, ins, '_a'))
        s.append(self.wr(dst, ins, '_r') + ' }')
        self.emit(' '.join(s))

    def i_cmpxchg(self, ins, need, live):
        dst, src = ins.ops
        size = dst[1]
        acc = {1: 'AL', 2: 'AX', 4: 'EAX'}[size]
        self.emit(f'{{ {UT[size]} _d = {self.rd(dst, ins)}; FLAGS_SUB({acc}, _d, {size * 8}); '
                  f'if (cpu.zf) {self.wr(dst, ins, self.rd(src, ins))} else {acc} = _d; }}')

    def i_clc(self, ins, need, live):
        self.emit('cpu.cf = 0;')

    def i_stc(self, ins, need, live):
        self.emit('cpu.cf = 1;')

    def i_cmc(self, ins, need, live):
        self.emit('cpu.cf ^= 1;')

    def i_cld(self, ins, need, live):
        self.emit('cpu.df = 0;')

    def i_std(self, ins, need, live):
        self.emit('cpu.df = 1;')

    def i_cli(self, ins, need, live):
        self.emit('rt_cli();')

    def i_sti(self, ins, need, live):
        self.emit('rt_sti();')

    def i_lahf(self, ins, need, live):
        self.emit('AH = (uint8_t)((cpu.sf << 7) | (cpu.zf << 6) | (cpu.af << 4) | (cpu.pf << 2) | 2 | cpu.cf);')

    def i_sahf(self, ins, need, live):
        self.emit('{ uint8_t _f = AH; cpu.sf = (_f >> 7) & 1; cpu.zf = (_f >> 6) & 1; cpu.af = (_f >> 4) & 1; '
                  'cpu.pf = (_f >> 2) & 1; cpu.cf = _f & 1; }')

    def i_aam(self, ins, need, live):
        base = ins.ops[0][2] & 0xFF if ins.ops else 10
        self.emit(f'{{ uint8_t _a = AL; AH = _a / {base}; AL = _a % {base}; cpu.zf = AL == 0; '
                  f'cpu.sf = AL >> 7; cpu.pf = PARITY(AL); }}')

    def i_aad(self, ins, need, live):
        base = ins.ops[0][2] & 0xFF if ins.ops else 10
        self.emit(f'{{ AL = (uint8_t)(AL + AH * {base}); AH = 0; cpu.zf = AL == 0; '
                  f'cpu.sf = AL >> 7; cpu.pf = PARITY(AL); }}')

    def lseg(self, ins, seg):
        dst, src = ins.ops
        ea = self.ea(src, ins)
        size = dst[1]
        self.emit(f'{{ uint32_t _p = {ea}; {UT[size]} _o = {RDF[size]}(_p); '
                  f'{self.segload}({seg}, RW(_p + {size})); {self.reg(dst[2])} = _o; }}')

    def i_les(self, ins, need, live):
        self.lseg(ins, 'SEG_ES')

    def i_lds(self, ins, need, live):
        self.lseg(ins, 'SEG_DS')

    def i_lfs(self, ins, need, live):
        self.lseg(ins, 'SEG_FS')

    def i_lgs(self, ins, need, live):
        self.lseg(ins, 'SEG_GS')

    def i_lss(self, ins, need, live):
        self.lseg(ins, 'SEG_SS')

    def special(self, ins, dst=None, arg='0'):
        call = f'rt_special({ins.addr:#x}u, "{ins.mn}", {arg})'
        if dst is not None:
            self.emit(self.wr(dst, ins, f'({UT[dst[1]]}){call}'))
        else:
            self.emit(call + ';')

    def i_smsw(self, ins, need, live):
        self.special(ins, ins.ops[0])

    def i_sldt(self, ins, need, live):
        self.special(ins, ins.ops[0])

    def i_str(self, ins, need, live):
        self.special(ins, ins.ops[0])

    def i_lar(self, ins, need, live):
        self.special(ins, ins.ops[0], self.rd(ins.ops[1], ins))

    def i_lsl(self, ins, need, live):
        self.special(ins, ins.ops[0], self.rd(ins.ops[1], ins))

    def i_verr(self, ins, need, live):
        self.special(ins, None, self.rd(ins.ops[0], ins))

    i_verw = i_verr

    def i_sidt(self, ins, need, live):
        self.special(ins, None, self.ea(ins.ops[0], ins))

    i_sgdt = i_sidt

    def i_arpl(self, ins, need, live):
        raise NotImplementedError('arpl')

    def i_cpuid(self, ins, need, live):
        self.special(ins)

    def i_rdtsc(self, ins, need, live):
        self.special(ins)

    def i_clts(self, ins, need, live):
        self.special(ins)

    def i_in(self, ins, need, live):
        dst, port = ins.ops
        size = dst[1]
        p = self.rd(port, ins, 2) if port[0] == 'imm' else 'DX'
        self.emit(f'{self.reg(dst[2])} = rt_in{size * 8}({p});')

    def i_out(self, ins, need, live):
        port, src = ins.ops
        size = src[1]
        p = self.rd(port, ins, 2) if port[0] == 'imm' else 'DX'
        self.emit(f'rt_out{size * 8}({p}, {self.reg(src[2])});')

    def strio(self, ins, out, size):
        step = f'STR_STEP({size})'
        if out:
            sb = self.src_base(ins)
            one = f'rt_out{size * 8}(DX, {RDF[size]}(ESI + {sb})); ESI += {step};'
        else:
            one = f'{WRF[size]}(EDI + cpu.sbase[SEG_ES], rt_in{size * 8}(DX)); EDI += {step};'
        if ins.rep:
            self.emit(f'while (ECX) {{ {one} ECX--; }}')
        else:
            self.emit(one)

    def i_insb(self, ins, need, live):
        self.strio(ins, False, 1)

    def i_insd(self, ins, need, live):
        self.strio(ins, False, 4)

    def i_outsb(self, ins, need, live):
        self.strio(ins, True, 1)

    def i_outsd(self, ins, need, live):
        self.strio(ins, True, 4)

    def string(self, ins):
        mn = ins.mn
        base, sfx = mn[:-1], mn[-1]
        sb = self.src_base(ins)
        if ins.ad16 and not self.prog.mode16:
            raise NotImplementedError('16-bit address string op')
        if base in ('stos', 'scas'):
            arg = ''
        else:
            arg = sb
        if ins.rep:
            if base in ('scas', 'cmps'):
                pre = 'repe_' if ins.rep == 'rep' else 'repne_'
            else:
                pre = 'rep_'
        else:
            pre = ''
        rm = 'rm_' if self.prog.mode16 else ''
        self.emit(f'{rm}{pre}{base}{sfx}({arg});')

    def jcc(self, ins, c):
        t = ins.ops[0][2]
        self.emit(f'if ({CONDS[c][1]}) {self.goto(ins, t)}')

    def i_jecxz(self, ins, need, live):
        self.emit(f'if (ECX == 0) {self.goto(ins, ins.ops[0][2])}')

    def i_jcxz(self, ins, need, live):
        self.emit(f'if (CX == 0) {self.goto(ins, ins.ops[0][2])}')

    def i_loop(self, ins, need, live):
        r = 'CX' if ins.ad16 else 'ECX'
        self.emit(f'if (--{r} != 0) {self.goto(ins, ins.ops[0][2])}')

    def i_loope(self, ins, need, live):
        r = 'CX' if ins.ad16 else 'ECX'
        self.emit(f'if (--{r} != 0 && cpu.zf) {self.goto(ins, ins.ops[0][2])}')

    def i_loopne(self, ins, need, live):
        r = 'CX' if ins.ad16 else 'ECX'
        self.emit(f'if (--{r} != 0 && !cpu.zf) {self.goto(ins, ins.ops[0][2])}')

    def i_jmp(self, ins, need, live):
        op = ins.ops[0]
        if op[0] == 'imm':
            return self.emit(self.goto(ins, op[2]))
        tb = self.prog.table_for(ins)
        if tb:
            ea = self.ea(op, ins)
            self.emit(f'switch (RD({ea})) {{')
            for t in dict.fromkeys(tb):
                self.emit(f'case {t:#x}u: {self.goto(ins, t)}')
            self.emit(f'default: rt_bad_jump({ins.addr:#x}u, RD({ea})); return;')
            self.emit('}')
            return
        if self.prog.mode16:
            v = self.rd(op, ins, 2)
            return self.emit(f'{self.prog.prefix}dispatch({v}); return;')
        v = self.rd(op, ins, 4)
        self.emit(f'rt_jump({v}); return;')

    def i_ljmp(self, ins, need, live):
        if self.prog.mode16:
            return self.emit(f'rt_unimpl({ins.addr:#x}u, "far jump in real-mode code"); return;')
        op = ins.ops[0]
        if op[0] == 'mem':
            ea = self.ea(op, ins)
            self.emit(f'rt_jump(RD({ea})); return;')
        else:
            off = ins.ops[1][2] if len(ins.ops) > 1 else op[2]
            self.emit(f'rt_jump({off:#x}u); return;')

    def i_call(self, ins, need, live):
        op = ins.ops[0]
        ret = ins.end
        if self.prog.mode16:
            if op[0] == 'imm':
                return self.emit(f'RCALL({self.fn(op[2])}, {ret:#x}u, {ins.addr:#x}u);')
            v = self.rd(op, ins, 2)
            return self.emit(f'RCALLI({self.prog.prefix}dispatch, {v}, {ret:#x}u, {ins.addr:#x}u);')
        if 'ds' in self.b.seg_dynamic:
            self.emit(f'if (cpu.sbase[SEG_DS]) rt_ds_warning({ins.addr:#x}u);')
        if op[0] == 'imm':
            t = op[2]
            if t in self.prog.entries:
                return self.emit(f'CALL({self.fn(t)}, {ret:#x}u, {ins.addr:#x}u);')
            return self.emit(f'CALLI({t:#x}u, {ret:#x}u, {ins.addr:#x}u);')
        v = self.rd(op, ins, 4)
        self.emit(f'CALLI({v}, {ret:#x}u, {ins.addr:#x}u);')

    def i_lcall(self, ins, need, live):
        if self.prog.mode16:
            return self.emit(f'rt_unimpl({ins.addr:#x}u, "far call in real-mode code"); return;')
        op = ins.ops[0]
        ret = ins.end
        if op[0] == 'mem':
            ea = self.ea(op, ins)
            self.emit(f'{{ uint32_t _o = RD({ea}); PUSH32(cpu.sreg[SEG_CS]); '
                      f'CALLI(_o, {ret:#x}u, {ins.addr:#x}u); }}')
        else:
            off = ins.ops[1][2]
            self.emit(f'{{ PUSH32(cpu.sreg[SEG_CS]); CALLI({off:#x}u, {ret:#x}u, {ins.addr:#x}u); }}')

    def i_ret(self, ins, need, live):
        n = ins.ops[0][2] if ins.ops else 0
        self.emit(f'RRET({n});' if self.prog.mode16 else f'RET({n});')

    def i_retf(self, ins, need, live):
        n = ins.ops[0][2] if ins.ops else 0
        if self.prog.mode16:
            return self.emit(f'cpu.last_ret = RPOP16(); (void)RPOP16(); SP += {n}; return;')
        self.emit(f'cpu.last_ret = RD(ESP); ESP += {8 + n}; return;')

    def i_iretd(self, ins, need, live):
        self.emit('{ cpu.last_ret = RD(ESP); uint32_t _f = RD(ESP + 8); ESP += 12; SET_EFLAGS(_f); return; }')

    def i_iret(self, ins, need, live):
        if self.prog.mode16:
            return self.emit('{ cpu.last_ret = RPOP16(); (void)RPOP16(); uint16_t _f = RPOP16(); '
                             'SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | _f); return; }')
        self.emit('{ cpu.last_ret = RW(ESP); uint16_t _f = RW(ESP + 4); ESP += 6; '
                  'SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | _f); return; }')

    def i_int(self, ins, need, live):
        fn = 'rt_int_rm' if self.prog.mode16 else 'rt_int'
        self.emit(f'{fn}({ins.ops[0][2] & 0xFF:#x});')

    def i_int3(self, ins, need, live):
        self.emit('rt_int(3);')

    def i_into(self, ins, need, live):
        self.emit('if (cpu.of) rt_int(4);')

    def i_hlt(self, ins, need, live):
        self.emit('rt_hlt();')

    def i_ud2(self, ins, need, live):
        self.emit(f'rt_unimpl({ins.addr:#x}u, "ud2"); return;')

    # x87 is decoded from the raw opcode bytes because disassemblers disagree
    # on operand order for the fsub/fsubr/fdiv/fdivr register forms.
    def fpu(self, ins):
        b = ins.raw
        i = 0
        while b[i] in FPU_PREFIXES:
            i += 1
        opc = b[i]
        modrm = b[i + 1]
        mod, reg, rm = modrm >> 6, (modrm >> 3) & 7, modrm & 7
        e = self.emit
        if mod != 3:
            mem = [o for o in ins.ops if o[0] == 'mem']
            if not mem:
                raise NotImplementedError('fpu: no memory operand')
            ea = self.ea(mem[0], ins)
            arith = ['+', '*', 'com', 'comp', '-', '-r', '/', '/r']
            if opc in (0xD8, 0xDC, 0xDA, 0xDE):
                if opc == 0xD8:
                    v = f'FLD32({ea})'
                elif opc == 0xDC:
                    v = f'FLD64({ea})'
                elif opc == 0xDA:
                    v = f'(long double)(int32_t)RD({ea})'
                else:
                    v = f'(long double)(int16_t)RW({ea})'
                k = arith[reg]
                if k == 'com':
                    return e(f'FCOM(ST(0), {v});')
                if k == 'comp':
                    return e(f'FCOM(ST(0), {v}); FPOP();')
                if k.endswith('r'):
                    return e(f'ST(0) = {v} {k[0]} ST(0);')
                return e(f'ST(0) = ST(0) {k} {v};')
            if opc == 0xD9:
                if reg == 0:
                    return e(f'FPUSH(FLD32({ea}));')
                if reg == 2:
                    return e(f'FST32({ea}, ST(0));')
                if reg == 3:
                    return e(f'FST32({ea}, ST(0)); FPOP();')
                if reg == 4:
                    return e(f'FLDENV({ea});')
                if reg == 5:
                    return e(f'cpu.fcw = RW({ea});')
                if reg == 6:
                    return e(f'FNSTENV({ea});')
                if reg == 7:
                    return e(f'WW({ea}, cpu.fcw);')
            if opc == 0xDB:
                if reg == 0:
                    return e(f'FPUSH((long double)(int32_t)RD({ea}));')
                if reg == 1:
                    return e(f'WD({ea}, (uint32_t)(int32_t)truncl(ST(0))); FPOP();')
                if reg == 2:
                    return e(f'WD({ea}, (uint32_t)FIST32(ST(0)));')
                if reg == 3:
                    return e(f'WD({ea}, (uint32_t)FIST32(ST(0))); FPOP();')
                if reg == 5:
                    return e(f'FPUSH(FLD80({ea}));')
                if reg == 7:
                    return e(f'FST80({ea}, ST(0)); FPOP();')
            if opc == 0xDD:
                if reg == 0:
                    return e(f'FPUSH(FLD64({ea}));')
                if reg == 1:
                    return e(f'WQ({ea}, (uint64_t)(int64_t)truncl(ST(0))); FPOP();')
                if reg == 2:
                    return e(f'FST64({ea}, ST(0));')
                if reg == 3:
                    return e(f'FST64({ea}, ST(0)); FPOP();')
                if reg == 4:
                    return e(f'FRSTOR({ea});')
                if reg == 6:
                    return e(f'FNSAVE({ea});')
                if reg == 7:
                    return e(f'WW({ea}, FSTSW());')
            if opc == 0xDF:
                if reg == 0:
                    return e(f'FPUSH((long double)(int16_t)RW({ea}));')
                if reg == 1:
                    return e(f'WW({ea}, (uint16_t)(int16_t)truncl(ST(0))); FPOP();')
                if reg == 2:
                    return e(f'WW({ea}, (uint16_t)FIST16(ST(0)));')
                if reg == 3:
                    return e(f'WW({ea}, (uint16_t)FIST16(ST(0))); FPOP();')
                if reg == 5:
                    return e(f'FPUSH((long double)(int64_t)RQ({ea}));')
                if reg == 7:
                    return e(f'WQ({ea}, (uint64_t)FIST64(ST(0))); FPOP();')
            raise NotImplementedError(f'fpu mem {opc:#x}/{reg}')
        # register forms
        i_ = rm
        if opc == 0xD8:
            ops = ['+', '*', 'com', 'comp', '-', '-r', '/', '/r']
            k = ops[reg]
            if k == 'com':
                return e(f'FCOM(ST(0), ST({i_}));')
            if k == 'comp':
                return e(f'FCOM(ST(0), ST({i_})); FPOP();')
            if k.endswith('r'):
                return e(f'ST(0) = ST({i_}) {k[0]} ST(0);')
            return e(f'ST(0) = ST(0) {k} ST({i_});')
        if opc in (0xDC, 0xDE):
            pop = ' FPOP();' if opc == 0xDE else ''
            if opc == 0xDE and modrm == 0xD9:
                return e('FCOM(ST(0), ST(1)); FPOP(); FPOP();')
            if reg in (2, 3):
                return e(f'FCOM(ST(0), ST({i_}));' + (' FPOP();' if reg == 3 or opc == 0xDE else ''))
            # DC/DE: ST(i) = ST(i) op ST(0) ; E0 subr, E8 sub, F0 divr, F8 div
            k = {0: 'ST({i}) + ST(0)', 1: 'ST({i}) * ST(0)', 4: 'ST(0) - ST({i})', 5: 'ST({i}) - ST(0)',
                 6: 'ST(0) / ST({i})', 7: 'ST({i}) / ST(0)'}[reg].format(i=i_)
            return e(f'ST({i_}) = {k};{pop}')
        if opc == 0xD9:
            if reg == 0:
                return e(f'{{ long double _t = ST({i_}); FPUSH(_t); }}')
            if reg == 1:
                return e(f'{{ long double _t = ST(0); ST(0) = ST({i_}); ST({i_}) = _t; }}')
            if reg == 3:
                return e(f'ST({i_}) = ST(0); FPOP();')
            m = {0xD0: '', 0xE0: 'ST(0) = -ST(0);', 0xE1: 'ST(0) = fabsl(ST(0));',
                 0xE4: 'FCOM(ST(0), 0.0L);', 0xE5: 'FXAM();',
                 0xE8: 'FPUSH(1.0L);', 0xE9: 'FPUSH(3.32192809488736234787031942948939018L);',
                 0xEA: 'FPUSH(1.44269504088896340735992468100189214L);',
                 0xEB: 'FPUSH(3.14159265358979323846264338327950288L);',
                 0xEC: 'FPUSH(0.301029995663981195213738894724493027L);',
                 0xED: 'FPUSH(0.693147180559945309417232121458176568L);', 0xEE: 'FPUSH(0.0L);',
                 0xF0: 'ST(0) = exp2l(ST(0)) - 1.0L;',
                 0xF1: 'ST(1) = ST(1) * log2l(ST(0)); FPOP();',
                 0xF2: 'ST(0) = tanl(ST(0)); FPUSH(1.0L);',
                 0xF3: 'ST(1) = atan2l(ST(1), ST(0)); FPOP();',
                 0xF4: '{ long double _v = ST(0); int _e = ilogbl(_v); ST(0) = (long double)_e; FPUSH(scalbnl(_v, -_e)); }',
                 0xF5: '{ ST(0) = remainderl(ST(0), ST(1)); cpu.fsw &= ~FSW_C2; }',
                 0xF6: 'cpu.ftop = (cpu.ftop - 1) & 7;', 0xF7: 'cpu.ftop = (cpu.ftop + 1) & 7;',
                 0xF8: 'FPREM();', 0xF9: 'ST(1) = ST(1) * log2l(ST(0) + 1.0L); FPOP();',
                 0xFA: 'ST(0) = sqrtl(ST(0));',
                 0xFB: '{ long double _t = ST(0); ST(0) = sinl(_t); FPUSH(cosl(_t)); }',
                 0xFC: 'ST(0) = FROUND(ST(0));', 0xFD: 'ST(0) = ldexpl(ST(0), (int)truncl(ST(1)));',
                 0xFE: 'ST(0) = sinl(ST(0));', 0xFF: 'ST(0) = cosl(ST(0));'}
            if modrm in m:
                return e(m[modrm])
        if opc == 0xDA and modrm == 0xE9:
            return e('FCOM(ST(0), ST(1)); FPOP(); FPOP();')
        if opc == 0xDB:
            if modrm == 0xE2:
                return e('cpu.fsw &= 0x7F00;')
            if modrm == 0xE3:
                return e('FNINIT();')
            if modrm in (0xE0, 0xE1, 0xE4):
                return  # feni/fdisi/fsetpm: no-ops
            if 0xE8 <= modrm <= 0xF7:
                return e(f'FCOMI(ST(0), ST({i_}));')
        if opc == 0xDD:
            if reg == 0:
                return  # ffree
            if reg == 2:
                return e(f'ST({i_}) = ST(0);')
            if reg == 3:
                return e(f'ST({i_}) = ST(0); FPOP();')
            if reg == 4:
                return e(f'FCOM(ST(0), ST({i_}));')
            if reg == 5:
                return e(f'FCOM(ST(0), ST({i_})); FPOP();')
        if opc == 0xDF:
            if modrm == 0xE0:
                return e('AX = FSTSW();')
            if 0xE8 <= modrm <= 0xF7:
                return e(f'FCOMI(ST(0), ST({i_})); FPOP();')
        raise NotImplementedError(f'fpu reg {opc:#x} {modrm:#x}')
