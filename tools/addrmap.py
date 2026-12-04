#!/usr/bin/env python3
"""Find the addresses of one S2.EXE in another build of the game.

    tools/addrmap.py FROM.EXE TO.EXE ADDRESS...
    tools/addrmap.py FROM.EXE TO.EXE --header FROM_ADDR.H > TO_ADDR.H

Builds of the game from the same sources (other languages, for example)
have the same code, but code and variables sit at other places. Both files
are relocated as the recompiler does it, and their relocation records are
walked side by side: a record in one build pairs with the record at the
same point in the other. The pairs give

- for data, the address each instruction uses in the other build (a
  variable referenced anywhere in the code maps exactly);
- for code, how far each stretch of code moved; inside a stretch that
  moved as a whole an address maps by that distance, elsewhere the bytes
  around it are searched for in the other build.

Every result is checked against the bytes at both addresses. A line marked
CHECK needs a look by hand (see docs/development.md).

--header reads a C header of addresses (`#define NAME 00448b58` for
functions, `#define NAME 0x5f7928u` for data) and prints it with the
other build's values.
"""
import argparse
import bisect
import collections
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from le import LEFile  # noqa: E402

DELTA = 0x400000            # where the recompiler loads the image
FIXUP_BYTES = {7: 4, 8: 4, 5: 2, 2: 2, 6: 6}
RESYNC_RUN = 8              # records that must agree after an edit
RESYNC_MAX = 400            # how far to look for that agreement
WINDOW = 24                 # bytes compared at a code address


class Build:
    def __init__(self, path):
        self.le = LEFile(path, DELTA)
        seen = set()
        self.fixups = []
        # a record that crosses a page boundary is listed for both pages
        for f in sorted(self.le.fixups, key=lambda f: f.src):
            if f.src not in seen:
                seen.add(f.src)
                self.fixups.append(f)
        self.masked = set()
        for f in self.fixups:
            for k in range(FIXUP_BYTES.get(f.kind, 4)):
                self.masked.add(f.src + k)

    def obj(self, addr):
        for o in self.le.objects:
            if o.base <= addr < o.end:
                return o
        return None

    def byte(self, addr):
        o = self.obj(addr)
        if o is None or addr in self.masked:
            return None
        return o.data[addr - o.base]

    def tokens(self):
        out, prev = [], 0
        for f in self.fixups:
            o = self.obj(f.src)
            out.append((o.index if o else 0, f.kind, f.target_obj, min(f.src - prev, 64)))
            prev = f.src
        return out


def align(a, b):
    """Pairs (fixup in a, fixup in b) of records at the same point."""
    ta, tb = a.tokens(), b.tokens()

    def agree(i, j):
        return all(i + k < len(ta) and j + k < len(tb) and ta[i + k] == tb[j + k]
                   for k in range(RESYNC_RUN))

    pairs, i, j = [], 0, 0
    while i < len(ta) and j < len(tb):
        if ta[i] == tb[j] or (ta[i][:3] == tb[j][:3] and agree(i + 1, j + 1)):
            pairs.append((a.fixups[i], b.fixups[j]))
            i += 1
            j += 1
            continue
        step = None
        for d in range(1, RESYNC_MAX):
            for di in range(d + 1):
                if agree(i + di, j + d - di):
                    step = (di, d - di)
                    break
            if step:
                break
        if not step:
            break
        i += step[0]
        j += step[1]
    return pairs


class Mapper:
    def __init__(self, a, b):
        self.a, self.b = a, b
        pairs = align(a, b)
        self.votes = collections.defaultdict(collections.Counter)
        for fa, fb in pairs:
            self.votes[fa.target][fb.target - fa.target] += 1
        self.targets = sorted(self.votes)
        self.src = [(fa.src, fb.src - fa.src) for fa, fb in pairs]
        self.src_keys = [s for s, _ in self.src]

    def same(self, x, y, before, after):
        """Bytes equal around x in a and y in b, and bytes compared."""
        equal = total = 0
        for k in range(-before, after):
            p, q = self.a.byte(x + k), self.b.byte(y + k)
            if p is None or q is None:
                continue
            total += 1
            equal += p == q
        return equal, total

    def code(self, x):
        i = bisect.bisect_right(self.src_keys, x)
        lo = self.src[i - 1][1] if i else 0
        hi = self.src[i][1] if i < len(self.src) else lo
        if lo == hi:
            eq, n = self.same(x, x + lo, 8, WINDOW)
            if n and eq == n:
                return x + lo, 'code, moved with its stretch'
        # Search the bytes from x within reach of both distances. Calls
        # into code that moved by another distance differ in their
        # relative operand, so a few bytes may differ; the best place
        # must stand out from the next best.
        scores = []
        for y in range(x + min(lo, hi) - 0x200, x + max(lo, hi) + 0x200):
            eq, n = self.same(x, y, 0, 2 * WINDOW)
            if n >= WINDOW:
                scores.append((eq / n, y))
        scores.sort(reverse=True)
        if scores and scores[0][0] >= 0.85 and (len(scores) == 1 or scores[1][0] < scores[0][0] - 0.15):
            how = 'code, found by its bytes'
            if scores[0][0] < 1:
                how += ' (%d%% equal, the rest are likely call operands)' % (100 * scores[0][0])
            return scores[0][1], how
        best = ', '.join('%#x %d%%' % (y, 100 * s) for s, y in scores[:3])
        return None, 'CHECK: code not found, best: ' + best

    def data(self, x):
        if x in self.votes:
            delta, n = self.votes[x].most_common(1)[0]
            if len(self.votes[x]) == 1:
                return x + delta, 'data, used by %d instructions' % n
            alts = ', '.join('%#x (%d)' % (x + d, c) for d, c in self.votes[x].most_common())
            return x + delta, 'CHECK: data, instructions disagree: ' + alts
        i = bisect.bisect_right(self.targets, x)
        lo = self.targets[i - 1] if i else None
        hi = self.targets[i] if i < len(self.targets) else None
        dl = self.votes[lo].most_common(1)[0][0] if lo is not None else None
        dh = self.votes[hi].most_common(1)[0][0] if hi is not None else None
        if dl is not None and dl == dh:
            return x + dl, 'data, between %#x and %#x' % (lo, hi)
        return x + (dl or 0), 'CHECK: data, neighbours moved by %s and %s' % (
            hex(dl) if dl is not None else '-', hex(dh) if dh is not None else '-')

    def map(self, x):
        o = self.a.obj(x)
        if o is None:
            return None, 'CHECK: not inside the image'
        if o.is_code:
            if x in self.votes and len(self.votes[x]) == 1:
                return x + self.votes[x].most_common(1)[0][0], 'code, referenced by address'
            return self.code(x)
        return self.data(x)


DEFINE = re.compile(r'^(#define\s+\w+\s+)(0x)?([0-9a-fA-F]{6,8})(u?)(.*)$')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('src')
    ap.add_argument('dst')
    ap.add_argument('addrs', nargs='*')
    ap.add_argument('--header')
    args = ap.parse_args()
    m = Mapper(Build(args.src), Build(args.dst))
    if args.header:
        unsure = 0
        for line in open(args.header):
            g = DEFINE.match(line.rstrip('\n'))
            if not g:
                sys.stdout.write(line)
                continue
            head, prefix, digits, suffix, rest = g.groups()
            y, how = m.map(int(digits, 16))
            if y is None:
                y = int(digits, 16)
            if how.startswith('CHECK'):
                unsure += 1
                print('/* %s */' % how)
            value = ('0x%x' % y) if prefix else ('%08x' % y)
            print(head + value + suffix + rest)
        if unsure:
            print('%d value(s) need checking by hand' % unsure, file=sys.stderr)
        return
    for s in args.addrs:
        x = int(s, 16)
        y, how = m.map(x)
        print('%#010x -> %s  %s' % (x, '%#010x' % y if y is not None else '?', how))


if __name__ == '__main__':
    main()
