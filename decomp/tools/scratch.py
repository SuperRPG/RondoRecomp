"""Which of the scratch bytes a function takes from its caller and which it gives back: $2000-$2017 (tmp, arg) and the few of CELLS. All
the others it writes are its own business: check.c doesn't compare them, and draft.py makes local variables of them.

    python decomp/tools/scratch.py          sums up what is found"""
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from program import CALL, INDIRECT, MODIFY, exits, is_bios, program  # noqa: E402

CELLS = [*range(0x2000, 0x2018), *range(0x26FF, 0x2705)]
BIT = {a: 1 << k for k, a in enumerate(CELLS)}
EVERY = (1 << len(CELLS)) - 1
UNKNOWN = 0b1111        # six calls into code that was never seen, the file menu's: they hand over a pointer or two
ELSEWHERE = "6B_800C_b82c"      # the file menu: at the same address as the level's own probe, and nobody wants what it
FILE_MENU = "69_51DD_6a3a"      # leaves to this one, its only caller
STORES = {"STA", "STX", "STY", "STZ"}
CHANGES = MODIFY | {"TSB", "TRB"} | {f"RMB{k}" for k in range(8)} | {f"SMB{k}" for k in range(8)}
MOVES = {"TII", "TDD", "TIN", "TIA", "TAI"}


def between(a, b):
    return sum(BIT[c] for c in CELLS if a <= c < b)


def cells(i):
    """(reads, may write, surely writes) of an instruction, calls apart"""
    mn, md, ops = i.mnemonic, i.mode, i.operands
    if mn in MOVES:
        src, dst, n = ops
        n = n or 0x10000
        rd = between(src, src + (2 if mn == "TAI" else n)) if mn != "TDD" else between(src - n + 1, src + 1)
        wr = 0 if mn == "TIA" else between(dst, dst + (1 if mn == "TIN" else n)) if mn != "TDD" else between(dst - n + 1, dst + 1)
        return rd, wr, wr
    if not ops:
        return 0, 0, 0
    if md in ("izp", "izy"):
        a = 0x2000 | ops[0]
        return BIT.get(a, 0) | BIT.get(a + 1, 0), 0, 0
    if md == "izx":
        return EVERY, 0, 0
    if md in ("zp", "zpr", "imzp"):
        b = BIT.get(0x2000 | ops[-1 if md == "imzp" else 0], 0)
    elif md in ("abs", "imab") and i.flow == "seq":
        b = BIT.get(ops[-1], 0)
    elif md in ("ind", "iax"):
        return between(ops[0], ops[0] + (2 if md == "ind" else 0x100)), 0, 0
    elif md in ("zpx", "zpy", "imzpx", "abx", "aby", "imabx"):
        a = ops[-1] | (0x2000 if "zp" in md else 0)
        # (tables that end before the next scratch byte, and pairs or a few after a base in the zero page)
        some = between(a, 0x26FF if a < 0x26FF else a + 6) if a >= 0x2018 else between(a, 0x2018)
        return (0, some, 0) if mn in STORES else (some, some if mn in CHANGES else 0, 0)
    else:
        return 0, 0, 0
    return (0, b, b) if mn in STORES else (b, b, b) if mn in CHANGES else (b, 0, 0)


def solve(fs):
    """sets f.takes, f.gives, f.clobbers (bits by CELLS) and f.live_after = {call's address: what is wanted after it}"""
    callers = defaultdict(int)
    for f in fs:
        f.takes, f.surely, f.clobbers, f.gives, f.told = 0, EVERY, 0, 0, 0
        for ts in [*f.calls.values(), *f.targets.values()]:
            for g in ts:
                callers[g] += 1
        f.told = sum(BIT[a] for a in {v[1] for r, v in f.known.items() if r in f.maydef and v[0] == "m"} if a in BIT)
        f.steps = {b: [(i, *cells(i)) for i in b.ins] for b in f.blocks.values()}
        f.ends = defaultdict(list)
        for b, k, ts, card in exits(f):
            f.ends[b].append((k, ts, card))

    def called(f, i):
        """the functions a call reaches, None: it may be anything"""
        if i.flow == INDIRECT and i.mnemonic != "JSR":
            return ()
        if i.flow not in (CALL, INDIRECT) or is_bios(i):
            return ()
        ts = f.calls.get(i.addr) or f.targets.get(i.addr)
        return ts and {g for g in ts if g.id != ELSEWHERE} or None

    def before(live, ts):
        if ts is None:
            return live | UNKNOWN
        if not ts:
            return live
        out = 0
        for t in ts:
            out |= t.takes | (live & ~(t.clobbers if apart(t) else t.surely))
        return out

    apart = lambda f: f.id.startswith(("70_A000_", "70_A313_"))        # the loop over the objects: one leaves the next nothing
    def backward(f, at_end, note=None):
        """what is wanted at each block's start, if at_end is wanted when f is done"""
        start = {b: 0 for b in f.blocks.values()}
        order = sorted(f.blocks.values(), key=lambda b: -b.pc)
        changed = True
        while changed:
            changed = False
            for b in order:
                live = 0
                for k, s in enumerate(b.succ):
                    if k not in b.tail:
                        live |= start[f.blocks[s]]
                for k, ts, card in f.ends[b]:
                    if card is not None or ts is None:
                        live |= at_end
                    else:
                        live |= before(at_end, ts or None)
                for i, rd, _, wr in reversed(f.steps[b]):
                    ts = called(f, i)
                    if ts != ():
                        for g in ts or ():
                            live |= g.told
                        if note is not None:
                            note[i.addr] = note.get(i.addr, 0) | live
                        live = before(live, ts)
                    live = live & ~wr | rd
                if live | start[b] != start[b]:
                    start[b] |= live
                    changed = True
        return start[f.blocks[f.pc]]

    def surely(f):
        """what is written on every way through"""
        inn = {b: EVERY for b in f.blocks.values()}
        inn[f.blocks[f.pc]] = 0
        out, todo, end = {}, [f.blocks[f.pc]], EVERY
        ended = False
        while todo:
            b = todo.pop()
            got = inn[b]
            for i, _, _, wr in f.steps[b]:
                ts = called(f, i)
                if ts:
                    m = EVERY
                    for t in ts:
                        m &= t.surely
                    got |= m
                got |= wr
            if out.get(b) == got:
                continue
            out[b] = got
            for k, s in enumerate(b.succ):
                if k not in b.tail:
                    q = f.blocks[s]
                    if inn[q] & got != inn[q] or q not in out:
                        inn[q] &= got
                        todo.append(q)
        for b, got in out.items():
            for k, ts, card in f.ends[b]:
                ended = True
                m = 0
                if ts:
                    m = EVERY
                    for t in ts:
                        m &= t.surely
                end &= got | m
        return end if ended else EVERY

    changed = True
    while changed:
        changed = False
        for f in fs:
            s = surely(f)
            t = backward(f, 0)
            c = next((g.clobbers for g in fs if g.id == ELSEWHERE), 0) if f.id == FILE_MENU else 0
            for b in f.blocks.values():
                for i, _, w, _ in f.steps[b]:
                    c |= w
                    ts = called(f, i)
                    for g in ts or ():
                        c |= g.clobbers
                    if ts is None:
                        c = EVERY
                for _, ts, card in f.ends[b]:
                    if card is None and ts is not None and not ts:
                        c = EVERY
                    for g in ts or ():
                        c |= g.clobbers
            if (s, t, c) != (f.surely, f.takes, f.clobbers):
                f.surely, f.takes, f.clobbers = s, t, c
                changed = True
    for f in fs:
        if any(b.term == "rti" for b in f.blocks.values()):
            f.gives = EVERY
        # a register that is known to hold a variable afterwards: the C reads that instead (lift.py)
        f.gives |= f.told
        f.never = EVERY if apart(f) else 0
        for b in f.blocks.values():
            for _, ts, _ in f.ends[b]:
                for g in ts or ():
                    f.never |= g.clobbers if apart(g) else 0
    changed = True
    while changed:
        changed = False
        for f in fs:
            f.live_after = {}
            backward(f, f.gives, f.live_after)
            for b in f.blocks.values():
                for i in b.ins:
                    for g in called(f, i) or ():
                        w = (f.live_after.get(i.addr, 0) | (f.gives if g.twice else 0)) & g.clobbers      # (it may end its caller too)
                        if w & ~g.gives & ~g.never:
                            g.gives |= w & ~g.never
                            changed = True
                for _, ts, _ in f.ends[b]:
                    for g in ts or ():
                        w = f.gives & g.clobbers
                        if w & ~g.gives & ~g.never:
                            g.gives |= w & ~g.never
                            changed = True
    for f in fs:
        # a function's locals: nobody hands them over or wants them, and no call has to do with them while they hold something
        shared = f.takes | f.gives
        for b in f.blocks.values():
            for i in b.ins:
                ts = called(f, i)
                if ts != ():
                    shared |= UNKNOWN if ts is None else 0
                    for g in ts or ():
                        shared |= g.takes | g.told | f.live_after.get(i.addr, 0) & g.clobbers
            for _, ts, _ in f.ends[b]:
                for g in ts or ():
                    shared |= g.takes
        f.local = f.clobbers & ~shared
    for f in fs:
        f.gives &= f.clobbers
        del f.steps, f.ends
    return fs


def named(bits, names=None):
    out = []
    for a in CELLS:
        if bits & BIT[a]:
            name, k = (names or {}).get(a, (None, None))
            out.append(f"B_{a:04X}" if name is None else name if k is None else f"{name}[{k if k < 10 else f'0x{k:X}'}]")
    return out


def main():
    fs = solve(program())
    print("functions", len(fs), "that write scratch", sum(bool(f.clobbers) for f in fs), "take some", sum(bool(f.takes) for f in fs), "give some", sum(bool(f.gives) for f in fs),
          "all of it", sum(f.gives == f.clobbers and bool(f.gives) for f in fs))
    print(Counter(bin(f.gives).count("1") for f in fs).most_common(12))


if __name__ == "__main__":
    main()
