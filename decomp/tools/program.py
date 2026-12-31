"""The game's functions as the other tools see them: map.py's result joined, cut into blocks, with the
registers each function takes and gives. Those come from the code and from all its callers; where a function
ran in the traces, a register it gives has to have been used after it (flow.h), or leftovers that nobody
wants would be handed all the way up.

A routine that the disc repeats at other addresses (stages carry their own copies) is one Function with
several Places; the addresses that differ between the places are its parameters (`varies`).
"""
import os
import pickle
import sys
from collections import Counter, defaultdict
from functools import reduce
from operator import or_
from dataclasses import replace
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent), str(Path(__file__).resolve().parents[2] / "tools")]
from pce.huc6280 import BRANCH, CALL, HALT, INDIRECT, JUMP, OPCODES, RET, decode  # noqa: E402
from tracedata import WORK, flow, parts  # noqa: E402

REGS = ("a", "x", "y", "c", "z", "n", "v")
ALL = frozenset(REGS)
NZ = frozenset("zn")
F = frozenset

# System Card calls: registers read, registers set (runtime/pce/bios_hle.c)
BIOS = {3: ("", "a"), 6: ("a", "a"), 7: ("a", "a"), 8: ("", "a"), 9: ("a", "a"), 15: ("a", "a"), 17: ("", "a"), 18: ("", "a"),
        20: ("", "a"), 21: ("", "a"), 22: ("", "a"), 23: ("", "a"), 24: ("", "a"), 25: ("", "a"), 26: ("", "a"), 27: ("", "a"),
        28: ("", "a"), 30: ("", "xy"), 31: ("axy", ""), 32: ("", "a"), 33: ("", ""), 35: ("a", ""), 36: ("a", ""), 37: ("axy", "c"),
        54: ("", ""), 63: ("", "")}


def one(f, get, pc):
    """the instruction at pc of map.py's record f; a call of a routine that jumps through the table after
    the call is a jump through a table"""
    i = decode(get, pc)
    return replace(i, flow=INDIRECT) if i.flow == CALL and pc in f["targets"] else i


def takes_table(rd, t):
    """Is there a routine at t that jumps through the table right after its call, to the entry A tells?"""
    b = [rd(t + k) for k in range(12)]
    return b[:5] == [0x0A, 0x1A, 0xAA, 0x68, 0x8D] and b[7:9] == [0x68, 0x8D] and b[11] == 0x7C


class Block:
    __slots__ = ("pc", "ins", "succ", "term", "tail")

    def __init__(self, pc):
        self.pc = pc
        self.ins = []      # Instr
        self.succ = []     # block addresses: [target] or [taken, not taken]
        self.term = None   # 'goto' 'if' 'ret' 'rti' 'dispatch' 'halt'
        self.tail = {}     # succ index -> address in another function


class Function:
    def __init__(self, places, raw):
        self.places = places          # [(pc, hash)] , the first is the one shown
        self.raw = raw                # {(pc, hash): map.py's record}
        f = raw[places[0]]
        self.pc = f["pc"]
        self.f = f
        self.bank = min(f["banks"])
        self.ins = {}
        mem = {}
        for pc, b in f["ins"]:
            for k, v in enumerate(b):
                mem[pc + k & 0xFFFF] = v
        self.mem = mem
        for pc, b in f["ins"]:
            self.ins[pc] = one(f, mem.get, pc)
        self.ran = any(raw[p]["ran"] for p in places)
        self.size = sum(len(b) for _, b in f["ins"])
        self.varies = {}              # instruction address -> index of the parameter holding its operand
        self.values = {}              # place -> [operand values]
        self._vary()
        self.blocks = {}
        self._blocks()
        self.calls = {}               # call or jump site -> set of Function
        self.targets = {}             # dispatch site -> set of Function
        self.unknown = set()          # sites with a target no function is known for
        self.maydef = F()
        self.uses = F()
        self.out = F()
        self.name = None
        self.unused_carry = None

    @property
    def id(self):
        return f"{self.bank:02X}_{self.pc:04X}_{self.places[0][1][:4]}"

    def _vary(self):
        """operands that are not the same in every place"""
        base = self.pc
        rows = {}
        for p in self.places:
            for (pc0, b0), (pc, b) in zip(self.f["ins"], self.raw[p]["ins"]):
                if b != b0:
                    rows.setdefault(pc0, {})
        keys = []
        for pc0 in sorted(rows):
            i = self.ins[pc0]
            vals = []
            for p in self.places:
                b = dict(self.raw[p]["ins"])[p[0] + pc0 - base]
                vals.append(b[1] | b[2] << 8)
            inside = all(any(p[0] + q - base == v for q in self.ins) for p, v in zip(self.places, vals))
            if (i.flow in (CALL, JUMP)) and inside:
                continue                              # jumps within itself
            keys.append((pc0, tuple(vals)))
        params = {}
        for pc0, vals in keys:
            i = self.ins[pc0]
            if i.flow in (CALL, JUMP):
                continue                              # which function it calls: see link()
            params.setdefault(vals, len(params))
            self.varies[pc0] = params[vals]
        self.params = list(params)

    def _blocks(self):
        ins = self.ins
        heads = {self.pc}
        for pc, i in ins.items():
            if i.flow == BRANCH:
                heads |= {i.target, i.next_addr}
            elif i.flow == JUMP:
                heads.add(i.target)
        for pc in sorted(h for h in heads if h in ins):
            b = Block(pc)
            q = pc
            while True:
                i = ins[q]
                b.ins.append(i)
                if i.flow in (RET, HALT):
                    b.term = "rti" if i.mnemonic == "RTI" else "halt" if i.flow == HALT else "ret"
                    break
                if i.flow == INDIRECT:
                    b.term = "dispatch"
                    break
                if i.flow == BRANCH:
                    b.term = "if"
                    b.succ = [i.target, i.next_addr]
                    break
                if i.flow == JUMP:
                    b.term = "goto"
                    b.succ = [i.target]
                    break
                q = i.next_addr
                if q in heads or q not in ins:
                    b.term = "goto"
                    b.succ = [q]
                    break
            for k, s in enumerate(b.succ):
                if s not in ins:
                    b.tail[k] = s
            self.blocks[pc] = b


def operand(i):
    return i.operands[0] if i.operands else None


def effect(i):
    """registers an instruction reads and sets (calls apart)"""
    mn, md = i.mnemonic, i.mode
    use, d = set(), set()
    if md in ("zpx", "izx", "abx", "iax", "imzpx", "imabx"):
        use.add("x")
    if md in ("zpy", "izy", "aby"):
        use.add("y")
    if mn in ("LDA", "PLA", "CLA", "TXA", "TYA", "TMA"):
        d.add("a")
    if mn in ("LDX", "PLX", "CLX", "TAX", "INX", "DEX", "TSX"):
        d.add("x")
    if mn in ("LDY", "PLY", "CLY", "TAY", "INY", "DEY"):
        d.add("y")
    if mn in ("LDA", "LDX", "LDY", "PLA", "PLX", "PLY", "TAX", "TAY", "TXA", "TYA", "TSX", "INX", "DEX", "INY", "DEY", "AND", "ORA", "EOR",
              "ADC", "SBC", "CMP", "CPX", "CPY", "ASL", "LSR", "ROL", "ROR", "INC", "DEC", "BIT", "TSB", "TRB", "TST"):
        d |= NZ
    if mn in ("STA", "TAX", "TAY", "PHA", "AND", "ORA", "EOR", "ADC", "SBC", "CMP", "BIT", "TSB", "TRB", "TAM", "SAX", "SAY"):
        use.add("a")
    if mn in ("STX", "TXA", "PHX", "CPX", "INX", "DEX", "SAX", "SXY", "TXS"):
        use.add("x")
    if mn in ("STY", "TYA", "PHY", "CPY", "INY", "DEY", "SAY", "SXY"):
        use.add("y")
    if mn in ("AND", "ORA", "EOR", "ADC", "SBC"):
        d.add("a")
    if mn == "SAX":
        d |= {"a", "x"}
    if mn == "SAY":
        d |= {"a", "y"}
    if mn == "SXY":
        d |= {"x", "y"}
    if mn in ("ADC", "SBC", "ROL", "ROR"):
        use.add("c")
    if mn in ("ADC", "SBC", "CMP", "CPX", "CPY", "ASL", "LSR", "ROL", "ROR", "CLC", "SEC"):
        d.add("c")
    if mn in ("ADC", "SBC", "BIT", "TSB", "TRB", "TST", "CLV"):
        d.add("v")
    if md == "acc":
        use.add("a")
        d.add("a")
    if mn == "PHP":
        use |= {"c", "z", "n"}
    if mn == "PLP":
        d |= {"c", "z", "n", "v"}
    if mn in ("BEQ", "BNE"):
        use.add("z")
    if mn in ("BPL", "BMI"):
        use.add("n")
    if mn in ("BCS", "BCC"):
        use.add("c")
    if mn in ("BVS", "BVC"):
        use.add("v")
    if mn in ("TII", "TDD", "TIN", "TIA", "TAI"):
        pass                                          # keeps A, X and Y (pushed and pulled)
    return F(use), F(d)


SAVES = {"PHA": "a", "PHX": "x", "PHY": "y"}
PULLS = {"PLA": "a", "PLX": "x", "PLY": "y"}


def stack_depths(f):
    """How deep the stack is before each instruction, counted from the function's entry: f.depth. Below it
    is only the return address: pulling that (PLA PLA RTS) returns to the caller's caller. f.twice: it does
    that on some of its ways. f.odd: what isn't understood."""
    f.depth, f.odd, f.twice, f.leaves = {}, set(), False, {}     # f.leaves: the depth at each block's end
    todo = [(None, 0, f.pc, 0)]
    while todo:
        b, k, pc, d = todo.pop()          # block b goes on to pc, as its k-th way
        q = f.blocks[pc]
        if f.depth.get(q.ins[0].addr, d) != d:
            # an end shared by ways with different stacks: one of its own for each
            n = next((c for c in range(pc + 0x10000, 0x100000, 0x10000) if c not in f.blocks or f.depth.get(c) == d), None)
            if q.term != "ret" or any(i.flow == CALL for i in q.ins):
                f.odd.add(("depth", b.pc))
                continue
            if n not in f.blocks:
                c = f.blocks[n] = Block(n)
                c.term = q.term
                for i in q.ins:
                    j = replace(i, addr=n + i.addr - pc)
                    c.ins.append(j)
                    f.ins[j.addr] = j
            b.succ[k] = pc = n
        if f.blocks[pc].ins[0].addr in f.depth:
            continue
        b = f.blocks[pc]
        for i in b.ins:
            f.depth[i.addr] = d
            mn = i.mnemonic
            if mn in SAVES or mn == "PHP":
                d += 1
            elif mn in PULLS or mn == "PLP":
                d -= 1
            elif mn == "TXS":
                f.odd.add(("txs", i.addr))
        f.leaves[b.pc] = d
        out = b.term in ("ret", "rti", "dispatch") or b.tail
        if out and d not in (0, -2):
            f.odd.add(("exit", d))
        if out and d == -2:
            f.twice = True
        for k, t in enumerate(b.succ):
            if k in b.tail:
                continue
            todo.append((b, k, t, d))


def carry_unused(f):
    """the ROL A and ROR A whose carry in only gets to bits that an AND or ORA soon after covers"""
    out = set()
    for b in f.blocks.values():
        for k, i in enumerate(b.ins):
            if i.mnemonic not in ("ROL", "ROR") or i.mode != "acc":
                continue
            bit = 0 if i.mnemonic == "ROL" else 7
            for q in b.ins[k + 1:]:
                if q.mnemonic in ("ROL", "ASL", "ROR", "LSR") and q.mode == "acc":
                    bit += 1 if q.mnemonic in ("ROL", "ASL") else -1
                    if not 0 <= bit < 8:
                        break
                elif q.mnemonic in ("AND", "ORA") and q.mode == "imm":
                    if q.operands[0] >> bit & 1 == (q.mnemonic == "ORA"):
                        out.add(i.addr)
                        break
                elif q.mnemonic not in ("EOR", "CLC", "SEC"):
                    break
    return out


def effects(f, i):
    """[(set, read, pure)] of an instruction, with stack places as registers of their own. What a pure one
    reads only counts if something it sets is used."""
    mn = i.mnemonic
    d = f.depth.get(i.addr, 0)
    if i.flow == INDIRECT and mn == "JSR":
        return [(F("axczn"), F("a"), False)]
    if f.odd and (mn in SAVES or mn in PULLS):
        return [(F(), F(SAVES[mn]), False)] if mn in SAVES else [(F([PULLS[mn]]) | NZ, F(), False)]
    if mn in SAVES:
        return [(F([f"s{d}"]), F(SAVES[mn]), True)]
    if mn == "PHP":
        return [(F([f"s{d}{r}"]), F(r), True) for r in "cznv"]
    if mn in PULLS:
        return [(F([PULLS[mn]]) | NZ, F([f"s{d - 1}"]), True)]
    if mn == "PLP":
        return [(F(r), F([f"s{d - 1}{r}"]), True) for r in "cznv"]
    if mn == "SAX":
        return [(F("a"), F("x"), True), (F("x"), F("a"), True)]
    if mn == "SAY":
        return [(F("a"), F("y"), True), (F("y"), F("a"), True)]
    if mn == "SXY":
        return [(F("x"), F("y"), True), (F("y"), F("x"), True)]
    u, df = effect(i)
    if mn in ("ROL", "ROR") and i.mode == "acc":
        if f.unused_carry is None:
            f.unused_carry = carry_unused(f)
        if i.addr in f.unused_carry:
            u = u - {"c"}
    pure = bool(df) and mn not in ("TSB", "TRB", "INC", "DEC", "ASL", "LSR", "ROL", "ROR") or i.mode == "acc"
    if not pure and df and mn in ("INC", "DEC", "ASL", "LSR", "ROL", "ROR"):
        return [(F(), u, False), (df, F(), True)]
    return [(df, u, pure)]


def is_bios(i):
    return i.flow in (CALL, JUMP) and i.target is not None and i.target >= 0xE000


def whereabouts(raw):
    """(part, state, bank, address) -> the function the same context has there"""
    here = {}
    for k, f in raw.items():
        for part, st, area in f["contexts"]:
            for b in f["banks"]:
                here.setdefault((part, st, b, f["pc"]), k)
    return here


def leaves(f, k, t, here):
    """functions reached by jumping or falling from f to address t"""
    return {here[(c[0], c[1], m[t >> 13], t)] for c in f["contexts"] for m in f["mprs"] if (c[0], c[1], m[t >> 13], t) in here}


def ways(f):
    """(address of the instruction, Instr, addresses it goes on to inside the function, those outside)"""
    code = dict(f["ins"])
    mem = {pc + n & 0xFFFF: v for pc, b in f["ins"] for n, v in enumerate(b)}
    for pc, b in f["ins"]:
        i = one(f, mem.get, pc)
        outs = [i.target] if i.flow in (BRANCH, JUMP) else []
        if i.flow not in (JUMP, INDIRECT, RET, HALT):
            outs.append(i.next_addr)
        yield pc, i, [t for t in outs if t in code], [t for t in outs if t not in code]


def fold_endings(raw, here):
    """An ending that several routines share and that pulls what they pushed is part of each of them."""
    count = 0
    for k in list(raw):
        while True:
            f = raw[k]
            if not any(b[0] in (0x48, 0xDA, 0x5A, 0x08) for _, b in f["ins"]):
                break
            w = {pc: (i, ins, outs) for pc, i, ins, outs in ways(f)}
            depth, todo, take = {}, [(f["pc"], 0)], None
            while todo:
                pc, d = todo.pop()
                if pc in depth:
                    continue
                depth[pc] = d
                i, ins, outs = w[pc]
                d += (i.mnemonic in ("PHA", "PHX", "PHY", "PHP")) - (i.mnemonic in ("PLA", "PLX", "PLY", "PLP"))
                todo += [(t, d) for t in ins]
                for t in outs:
                    ts = leaves(f, k, t, here) if t < 0xE000 else ()
                    if d > 0 and len(ts) == 1:
                        take = next(iter(ts))
            if take is None or take == k:
                break
            g = raw[take]
            have = dict(f["ins"])
            if all(pc in have for pc, _ in g["ins"]):
                break
            new = dict(f)
            new["ins"] = sorted({**have, **dict(g["ins"])}.items())
            for what in ("calls", "targets"):
                new[what] = {**f[what], **{s: v for s, v in g[what].items() if s not in f[what]}}
            new["mprs"] = list(dict.fromkeys(list(f["mprs"]) + list(g["mprs"])))
            raw[k] = new
            count += 1
    return count


def reached(raw, here):
    reach = {}
    for k, f in raw.items():
        r = reach[k] = {}
        code = dict(f["ins"])
        for site, tos in f["calls"].items():
            if code[site][0] not in (0x20, 0x44, 0x6C, 0x7C):
                continue
            got = r.setdefault(site - k[0], set())
            for b, t in tos:
                if t < 0xE000:
                    got |= {here[(c[0], c[1], b, t)] for c in f["contexts"] if (c[0], c[1], b, t) in here}
        for pc, i, ins, outs in ways(f):
            for t in outs:
                if t < 0xE000:
                    got = {here[c[0], c[1], b, a] for b, a in f["calls"].get(pc, ()) for c in f["contexts"] if (c[0], c[1], b, a) in here} if i.mnemonic == "JMP" else ()
                    r.setdefault(("tail", pc - k[0], t if i.mnemonic == "JMP" else t - k[0]), set()).update(got or leaves(f, k, t, here))
    return reach


def placed_calls(raw, funcs, at, reach):
    """What each call passes for the addresses that depend on where its target is: fn.passes[site] is a
    list, one for each of the target's params: ("k", address) or ("p", number of the caller's own param).
    A site that isn't there reaches no one place: the address decides at run time (fn.address[site])."""
    def lands(k):
        """past a routine that is only a jump"""
        seen = set()
        while k not in seen:
            seen.add(k)
            f = raw[k]
            if len(f["ins"]) != 1 or f["ins"][0][1][0] not in (0x4C, 0x80):
                break
            ts = [t for s, t in reach[k].items() if isinstance(s, tuple)]
            if len(ts) != 1 or len(ts[0]) != 1:
                break
            k = next(iter(ts[0]))
        return k

    def param(fn, vals):
        if len(set(vals)) == 1:
            return ("k", vals[0])
        if tuple(vals) not in fn.params:
            fn.params.append(tuple(vals))
        return ("p", fn.params.index(tuple(vals)))
    sites = []
    for fn in funcs:
        fn.passes, fn.address = {}, {}
        for site in reach[fn.places[0]]:
            tail = isinstance(site, tuple)
            pc = fn.pc + (site[1] if tail else site)
            i = fn.ins[pc]
            if i.flow == INDIRECT:
                continue
            rows = []
            for p in fn.places:
                r = reach[p]
                if tail:
                    r = next(v for s, v in r.items() if isinstance(s, tuple) and s[1] == site[1] and (i.mnemonic == "JMP" or s[2] == site[2]))
                    to = dict(raw[p]["ins"])[p[0] + site[1]] if i.mnemonic == "JMP" else None
                else:
                    r = r[site]
                    to = dict(raw[p]["ins"])[p[0] + site]
                rows.append((to[1] | to[2] << 8 if to and to[0] in (0x20, 0x4C) else (p[0] + site[2] if tail else i.target - fn.pc + p[0]), {lands(k) for k in r}))
            sites.append((fn, ("tail", pc, i.target if i.mnemonic == "JMP" else fn.pc + site[2]) if tail else pc, rows))
    again = True
    while again:
        n = sum(len(f.params) for f in funcs)
        for fn, site, rows in sites:
            gs = {at[k] for _, ks in rows for k in ks}
            if len(gs) == 1 and all(len(ks) == 1 for _, ks in rows):
                g = next(iter(gs))
                fn.passes[site] = [param(fn, [v[g.places.index(next(iter(ks)))] for _, ks in rows]) for v in g.params]
            elif gs:
                fn.passes.pop(site, None)
                fn.address[site] = param(fn, [t for t, _ in rows])
        again = sum(len(f.params) for f in funcs) != n
    # tables that lie equally far apart wherever the function is are one: ("p", number, how far into it)
    where = {}
    for fn in funcs:
        groups = {}
        for k, vals in enumerate(fn.params):
            groups.setdefault(tuple(v - vals[0] for v in vals), []).append(k)
        kept = []
        for ks in groups.values():
            first = min(ks, key=lambda k: fn.params[k][0])
            for k in ks:
                where[fn, k] = (len(kept), fn.params[k][0] - fn.params[first][0])
            kept.append(first)
        fn.kept_params = kept
    new = lambda fn, e: ("p", *where[fn, e[1]]) if e[0] == "p" else e
    for fn, site, rows in sites:
        if site in fn.passes:
            g = at[next(iter(rows[0][1]))]
            fn.passes[site] = [new(fn, fn.passes[site][k]) for k in g.kept_params]
        elif site in fn.address:
            fn.address[site] = new(fn, fn.address[site])
    for fn in funcs:
        fn.varies = {pc: where[fn, k] for pc, k in fn.varies.items()}
    for fn in funcs:
        fn.params = [fn.params[k] for k in fn.kept_params]

CONFIG = Path(__file__).resolve().parents[1] / "config"


def load_functions():
    raw = pickle.loads((WORK / "map.pickle").read_bytes())

    def shape(f):
        out = []
        for pc, b in f["ins"]:
            md = OPCODES[b[0]][1]
            if len(b) == 3 and md in ("abs", "abx", "aby", "ind", "iax"):
                a = b[1] | b[2] << 8
                if 0x4000 <= a < 0xE000:
                    out.append((pc - f["pc"], b[0]))
                    continue
            out.append((pc - f["pc"], b))
        return tuple(out)

    here = whereabouts(raw)
    fold_endings(raw, here)
    reach = reached(raw, here)            # function -> {site offset, or ("tail", site, target offset): raw keys}
    # copies of one routine: the same instructions apart from addresses, reaching the same routines
    cls = {k: shape(f) for k, f in raw.items()}
    n = 0
    while True:
        ids = {}
        num = {k: ids.setdefault(v, len(ids)) for k, v in cls.items()}
        if len(ids) == n:
            break
        n = len(ids)

        def sig(k):
            row = []
            for site, ts in reach[k].items():
                s = site if not isinstance(site, tuple) else ("tail", site[1])
                row.append((repr(s), frozenset("self" if t == k else num[t] for t in ts)))
            return num[k], frozenset(row)
        cls = {k: sig(k) for k in raw}
    groups = defaultdict(list)
    for k in raw:
        groups[num[k]].append(k)
    funcs, at = [], {}
    for ks in groups.values():
        ks.sort(key=lambda k: (not raw[k]["ran"], min(raw[k]["banks"]), k))
        fn = Function(ks, raw)
        funcs.append(fn)
        for k in ks:
            at[k] = fn
    for fn in funcs:
        for p in fn.places:
            for site, ts in reach[p].items():
                got = {at[t] for t in ts}
                if isinstance(site, tuple):
                    last = fn.pc + site[1]
                    i = fn.ins[last]
                    t0 = site[2] if i.mnemonic == "JMP" else fn.pc + site[2]
                    if i.mnemonic == "JMP":
                        t0 = i.target
                    fn.calls.setdefault(("tail", last, t0), set()).update(got)
                elif fn.ins[fn.pc + site].flow == INDIRECT:
                    fn.targets.setdefault(fn.pc + site, set()).update(got)
                else:
                    fn.calls.setdefault(fn.pc + site, set()).update(got)
    # a routine that is only a jump stands for the one it jumps to; past: the ones passed on the way, which
    # the C may still go through (call_at), so they have to give what their target does
    def thunk(fn):
        seen = passed[fn] = set()
        while len(fn.ins) == 1 and fn.ins[fn.pc].flow == JUMP and fn not in seen and fn.blocks[fn.pc].term == "goto" and 0 in fn.blocks[fn.pc].tail:
            seen.add(fn)
            ts = fn.calls.get(("tail", fn.pc, fn.blocks[fn.pc].tail[0]), ())
            if len(ts) != 1:
                break
            fn = next(iter(ts))
        return fn
    placed_calls(raw, funcs, at, reach)
    no = {r for r in (CONFIG / "not_code.tsv").read_text().split("\n") if r and r[0] != "#"}
    no = {f for f in funcs if f.id in no}
    funcs = [f for f in funcs if f not in no]
    for fn in funcs:
        fn.calls = {k: v - no for k, v in fn.calls.items()}
        fn.targets = {k: v - no for k, v in fn.targets.items()}
    passed = {}
    for fn in funcs:
        fn.past = defaultdict(set)
        for g in {g for v in [*fn.calls.values(), *fn.targets.values()] for g in v}:
            to = thunk(g)
            fn.past[to] |= passed[g] - {to}
    for fn in funcs:
        fn.calls = {k: {thunk(g) for g in v} for k, v in fn.calls.items() if isinstance(k, tuple) or fn.ins[k].flow == CALL}
        fn.targets = {k: {thunk(g) for g in v} for k, v in fn.targets.items()}
    for fn in funcs:
        for site, got in list(fn.calls.items()):
            if not got:
                fn.unknown.add(site)
    return funcs


def bios_effect(t):
    u, d = BIOS[(t - 0xE000) // 3]
    return F(u), F(d)


def group_effect(ts):
    """(takes, may set, always sets, known) of a call that reaches one of ts; `known`: what a register holds
    afterwards, where that can be said: ("in", r) what r held before, ("m", address) that variable, ("k", n)"""
    if not ts:
        return F("axyc"), ALL, F(), {}
    ts = list(ts)
    may = F().union(*(t.maydef for t in ts))
    must = F.intersection(*(t.mustdef for t in ts))
    known = {}
    for r in may:
        vals = {t.known.get(r, None) if r in t.maydef else ("in", r) for t in ts}
        if len(vals) == 1 and None not in vals:
            known[r] = vals.pop()
    return F().union(*(t.uses for t in ts)), may, must, known


def tail_targets(f, b, k):
    return f.calls.get(("tail", b.ins[-1].addr, b.tail[k]), ())


def exits(f):
    """(block, successor index or None, functions reached or None for a return, System Card address or None)"""
    for b in f.blocks.values():
        for k in b.tail:
            if b.tail[k] >= 0xE000:
                yield b, k, (), b.tail[k]
            else:
                yield b, k, tail_targets(f, b, k), None
        if b.term in ("ret", "rti"):
            yield b, None, None, None
        elif b.term == "dispatch":
            yield b, None, f.targets.get(b.ins[-1].addr, ()), None


def variable(i):
    """the fixed RAM address an instruction works on, or None"""
    if i.mode in ("zp", "zpr"):
        return 0x2000 | i.operands[0]
    if i.mode == "abs" and i.flow == "seq" and 0x2000 <= i.operands[0] < 0x4000:
        return i.operands[0]
    return None


WRITES = {"STA", "STX", "STY", "STZ", "TSB", "TRB"} | {f"RMB{k}" for k in range(8)} | {f"SMB{k}" for k in range(8)}
MODIFY = {"INC", "DEC", "ASL", "LSR", "ROL", "ROR"}


def solve_known(funcs):
    """f.writes: fixed variables a function may write (itself or below); f.known: see group_effect()"""
    for f in funcs:
        f.writes = set()
        for i in f.ins.values():
            if i.mnemonic in WRITES or i.mnemonic in MODIFY:
                v = variable(i)
                if v is not None:
                    f.writes.add(v)
                elif i.mode in ("zpx", "zpy"):
                    f.writes.add(-1)               # any zero-page variable
                elif i.mode in ("izp", "izx", "izy"):
                    f.writes.add(-2)               # through a pointer: not the zero page, by all that is seen
        f.below = set()
        for ts in list(f.calls.values()) + list(f.targets.values()):
            f.below |= set(ts)
    changed = True
    while changed:
        changed = False
        for f in funcs:
            n = len(f.writes)
            for g in f.below:
                f.writes |= g.writes
            changed |= len(f.writes) != n
    TOP = "top"

    def meet(a, b):
        return b if a == TOP else a if b == TOP or a == b else None

    def after_call(st, ts, i_site):
        if not ts:
            return {r: None for r in st}
        w = set().union(*(t.writes for t in ts))
        old = {r: (None if v and v != TOP and v[0] == "m" and (v[1] in w or (-1 in w and v[1] < 0x2100)) else v) for r, v in st.items()}
        new = dict(old)
        for r in F().union(*(t.maydef for t in ts)):
            got = TOP
            for t in ts:
                k = t.known_now.get(r, TOP) if r in t.maydef else ("in", r)
                if k != TOP and k is not None and k[0] == "in":
                    k = old[k[1]]
                got = meet(got, k)
            new[r] = got
        return new

    for f in funcs:
        f.known_now = {}
    changed = True
    while changed:
        changed = False
        for f in funcs:
            IN = {f.pc: {r: ("in", r) for r in REGS}}
            todo = [f.pc]
            result = {}
            outs, early = {}, {}
            while todo:
                pc = todo.pop()
                b = f.blocks[pc]
                st = dict(IN[pc])
                for i in b.ins:
                    mn = i.mnemonic
                    v = variable(i)
                    d = f.depth.get(i.addr, 0)
                    if i.flow == CALL:
                        if any(t.twice for t in f.calls.get(i.addr, ())):
                            for r, x in after_call(st, f.calls[i.addr], i.addr).items():
                                if r in REGS:
                                    early[pc, i.addr, r] = x
                        st = after_call(st, f.calls.get(i.addr, ()), i.addr) if not is_bios(i) else {r: None if r in bios_effect(i.target)[1] else x for r, x in st.items()}
                        continue
                    if mn in SAVES:
                        st[f"s{d}"] = st[SAVES[mn]]
                        continue
                    if mn == "PHP":
                        for r in "cznv":
                            st[f"s{d}{r}"] = st[r]
                        continue
                    if mn == "PLP":
                        for r in "cznv":
                            st[r] = st.get(f"s{d - 1}{r}")
                        continue
                    if mn in PULLS:
                        st[PULLS[mn]] = st.get(f"s{d - 1}")
                        st["z"] = st["n"] = None
                        continue
                    if mn in ("SAX", "SAY", "SXY"):
                        q, r = {"SAX": "ax", "SAY": "ay", "SXY": "xy"}[mn]
                        st[q], st[r] = st[r], st[q]
                        continue
                    if (mn in WRITES or mn in MODIFY) and i.mode != "acc":
                        for r, x in st.items():
                            if x and x != TOP and x[0] == "m" and (x[1] == v or (v is None and i.mode in ("zpx", "zpy") and x[1] < 0x2100) or
                                                                  (v is None and i.mode in ("abx", "aby") and x[1] >= i.operands[0] and x[1] < i.operands[0] + 0x100)):
                                st[r] = None
                    for r in effect(i)[1]:
                        st[r] = None
                    if mn in ("LDA", "LDX", "LDY"):
                        r = mn[2].lower()
                        st[r] = ("m", v) if v is not None else ("k", i.operands[0]) if i.mode == "imm" else None
                    elif mn in ("CLA", "CLX", "CLY"):
                        st[mn[2].lower()] = ("k", 0)
                    elif mn in ("TAX", "TAY", "TXA", "TYA"):
                        st[mn[2].lower()] = st[mn[1].lower()]
                    elif mn in ("STA", "STX", "STY") and v is not None and st[mn[2].lower()] is None:
                        st[mn[2].lower()] = ("m", v)
                outs[pc] = st
                for k, t in enumerate(b.succ):
                    if k in b.tail:
                        continue
                    if t not in IN:
                        IN[t] = dict(st)
                        todo.append(t)
                    else:
                        m = {r: meet(IN[t].get(r), st.get(r)) for r in set(IN[t]) | set(st)}
                        if m != IN[t]:
                            IN[t] = m
                            todo.append(t)
            for b, k, ts, card in exits(f):
                st = outs.get(b.pc)
                if st is None:
                    continue
                if card:
                    st = {r: None if r in bios_effect(card)[1] else x for r, x in st.items()}
                elif b.term == "dispatch" and b.ins[-1].mode == "ind":
                    # a pointer in RAM: not all it can reach is known; only what every known one leaves alone holds
                    new = after_call(st, ts, None)
                    st = {r: x if new.get(r) == x else None for r, x in st.items()}
                elif ts is not None:
                    st = after_call(st, ts, None)
                for r in REGS:
                    result[r] = meet(result.get(r, TOP), st[r])
            for (_, _, r), x in early.items():
                result[r] = meet(result.get(r, TOP), x)
            if result != f.known_now:
                f.known_now = result
                changed = True
    for f in funcs:
        f.known = {r: v for r, v in f.known_now.items() if r in f.maydef and v not in (None, TOP)}
        del f.known_now


def decimal_modes(funcs):
    """f.decimal: decimal mode (0, 1) as f is entered, all it can be; f.decimal_after: call site -> after it"""
    leave = defaultdict(set)              # (function, mode at its entry) -> modes it can leave
    called = {t for f in funcs for ts in [*f.calls.values(), *f.targets.values()] for t in ts if t is not f}
    enter = {f: set() if f in called else {0} for f in funcs}
    maybe = {t for f in funcs if any(i.mnemonic == "SED" for i in f.ins.values()) for ts in f.calls.values() for t in ts}
    changed = True
    while changed:
        changed = False
        for f in funcs:
            f.decimal_after = defaultdict(set)
            for d0 in tuple(enter[f]):
                seen, todo, out = set(), [(f.pc, d0)], set()

                def gone(ts, d):
                    nonlocal changed
                    for t in ts:
                        if d not in enter[t]:
                            enter[t].add(d)
                            changed = True
                    return set().union(*(leave[t, d] for t in ts)) if ts else {d}
                while todo:
                    pc, d = todo.pop()
                    if (pc, d) in seen:
                        continue
                    seen.add((pc, d))
                    b, ds = f.blocks[pc], {d}
                    for i in b.ins:
                        if i.mnemonic in ("SED", "CLD"):
                            ds = {int(i.mnemonic == "SED")}
                        elif i.flow == CALL and not is_bios(i):
                            ds = set().union(*(gone(f.calls.get(i.addr, ()), d) for d in ds))
                            f.decimal_after[i.addr] |= ds
                    if b.term in ("ret", "rti", "halt"):
                        out |= ds
                    elif b.term == "dispatch":
                        out |= set().union(*(gone(f.targets.get(b.ins[-1].addr, ()), d) for d in ds))
                    for k, t in enumerate(b.succ):
                        if k not in b.tail:
                            todo += [(t, d) for d in ds]
                        else:
                            out |= set().union(*(gone(tail_targets(f, b, k), d) for d in ds)) if t < 0xE000 else ds
                if not out <= leave[f, d0]:
                    leave[f, d0] |= out
                    changed = True
        if not changed:                   # a ring only reached from itself
            left = [f for f in funcs if not enter[f]]
            if left:                      # not one that adds: it may well be entered in decimal mode
                f = min(left, key=lambda f: f in maybe or any(i.mnemonic in ("ADC", "SBC", "CLD") for i in f.ins.values()))
                enter[f] = {0}
                changed = True
    for f in funcs:
        f.decimal = enter[f]
        f.decimal_after = dict(f.decimal_after)


def registers():
    """decomp/config/registers.tsv, what check.py found out: (function, "changes", "wants", "gives", "ignores" or "keeps") -> registers.
    changes: it doesn't keep them, as it seemed to. wants: what calls leave in them does matter to it.
    gives: what it leaves in them matters to some caller. ignores: it reads them, but they change nothing.
    keeps: it saves and restores them, in ways the code alone doesn't show."""
    path = CONFIG / "registers.tsv"
    out = {}
    if path.exists():
        for line in path.read_text().split("\n"):
            if line and line[0] != "#":
                name, what, rs = line.split("\t")
                out[name, what] = out.get((name, what), F()) | F(rs)
    return out


def settle_stacks(funcs):
    """Routines that leave with something pushed, for the one they jump to, or that pull what was pushed
    before (f.odd) work on the game's own stack in the C too: push() and pull(). f.net: what a function's
    returns leave on the stack. Only a jump leads to one that pulls more than its own: a call that seems to
    is a mistake of the map (another bank), and such a routine nothing leads to is a piece of others."""
    for f in funcs:
        f.net = {}
    more = True
    while more:
        more = False
        for f in funcs:
            for b, k, ts, card in exits(f):
                d = f.leaves.get(b.pc)
                if d is None:
                    continue
                for e in {d} if ts is None or card else {d + e for g in ts for e in g.net if g is not f}:
                    if e not in f.net and abs(e) < 16:
                        f.net[e] = more = True
    # f.pulls: how many bytes it pulls that its callers pushed; f.interrupts: it ends an interrupt
    for f in funcs:
        f.pulls = -min(f.net) if f.net and max(f.net) < 0 and -2 not in f.net else 0
        f.ends = {b.term for b in f.blocks.values() if b.term in ("ret", "rti")}
    more = True
    while more:
        more = False
        for f in funcs:
            for b, k, ts, card in exits(f):
                new = set().union({"ret"} if card else (), *(g.ends for g in ts or ())) - f.ends
                if new:
                    f.ends |= new
                    more = True
    for f in funcs:
        f.interrupts = f.ends == {"rti"}
    low = {f for f in funcs if f.net and max(f.net) < 0 and -2 not in f.net}
    for f in funcs:
        for site, ts in f.calls.items():
            if not isinstance(site, tuple):
                ts -= low
        for site, ts in f.targets.items():
            if ts - low:
                ts -= {g for g in low if f.depth[site] + max(g.net) < 0}
    # pieces of others: seen first after a call's return, or only jumped to, and nothing kept leads there
    piece = lambda f: (f in low or f.odd and not f.ran or all(f.raw[p]["kinds"] == {"tail"} for p in f.places) or takes_table(f.mem.get, f.pc)
                       or f.net and max(f.net) < 0 and all(f.raw[p]["kinds"] <= {"tail", "ran"} for p in f.places))
    todo = [f for f in funcs if not piece(f)]
    keep = set(todo)
    while todo:
        f = todo.pop()
        new = {g for ts in [*f.calls.values(), *f.targets.values()] for g in ts} - keep
        keep |= new
        todo += new
    funcs[:] = [f for f in funcs if f in keep]


def solve(funcs, grant=True):
    """what every function may set, takes (uses) and gives back (out), over the whole program"""
    for f in funcs:
        stack_depths(f)
    settle_stacks(funcs)
    more = True
    while more:                           # ending in one that returns twice is returning twice
        more = False
        for f in funcs:
            if not f.twice and any(g.twice for b, k, ts, card in exits(f) for g in ts or ()):
                f.twice = more = True
    for f in funcs:
        f.maydef, f.mustdef, f.uses, f.out, f.known = F(), ALL, F(), F(), {}
        f.fx = {i.addr: effects(f, i) for i in f.ins.values()}
        f.kept = F()
        f.refused = {}
    order = list(funcs)
    changed = True
    while changed:
        changed = False
        for f in order:
            d = set()
            for i in f.ins.values():
                for df, u, pure in f.fx[i.addr]:
                    d |= df
                if i.flow == CALL:
                    d |= bios_effect(i.target)[1] if is_bios(i) else group_effect(f.calls.get(i.addr, ()))[1]
            for b, k, ts, card in exits(f):
                if card:
                    d |= bios_effect(card)[1]
                elif ts is not None:
                    d |= group_effect(ts)[1]
            d = F(d) & ALL
            if d != f.maydef:
                f.maydef = d
                changed = True
    solve_known(funcs)
    seen, ran = flow()
    told = registers()
    of = lambda m: F(r for n, r in enumerate(REGS) if m >> n & 1)
    for f in funcs:
        got = [seen[b, pc, f.raw[pc, h]["ins"][0][1]] for pc, h in f.places for b in f.raw[pc, h]["banks"]
               if (b, pc, f.raw[pc, h]["ins"][0][1]) in seen]
        f.seen = None
        f.ran_ins = {f.pc + pc - p[0] for p in f.places for b in f.raw[p]["banks"] for pc, by in f.raw[p]["ins"] if (b, pc, by) in ran}
        if got:
            f.seen = tuple(of(m) for m in (reduce(or_, (g[n] for g in got)) for n in range(3))) + (sum(g[3] for g in got),)
            for r in "axy":
                if r in f.maydef and r not in f.seen[2] and f.known.get(r, ("m",))[0] == "m" and r not in told.get((f.id, "changes"), ""):
                    f.known[r] = ("in", r)
                    f.kept |= {r}                   # by what was seen: check.c has to confirm it
        for r in told.get((f.id, "keeps"), F()) & f.maydef:
            f.known[r] = ("in", r)
            f.kept |= {r}
    for f in funcs:
        f.maydef -= {r for r, v in f.known.items() if v == ("in", r)}      # kept as it was
        f.known = {r: v for r, v in f.known.items() if r in f.maydef}
    # what is set on every way through
    changed = True
    while changed:
        changed = False
        for f in order:
            IN = {pc: ALL for pc in f.blocks}
            IN[f.pc] = F()
            again = True
            while again:
                again = False
                OUT, early = {}, ALL
                for pc in sorted(f.blocks):
                    b = f.blocks[pc]
                    s = set(IN[pc])
                    for i in b.ins:
                        for df, u, pure in f.fx[i.addr]:
                            s |= df
                        if i.flow == CALL:
                            s |= bios_effect(i.target)[1] if is_bios(i) else group_effect(f.calls.get(i.addr, ()))[2]
                            if any(t.twice for t in f.calls.get(i.addr, ())):
                                early = early & s
                    OUT[pc] = s
                    for k, t in enumerate(b.succ):
                        if k not in b.tail and t != f.pc and not IN[t] <= s:
                            IN[t] = IN[t] & s
                            again = True
            result = ALL
            for b, k, ts, card in exits(f):
                result &= OUT[b.pc] | (bios_effect(card)[1] if card else group_effect(ts)[2] if ts is not None else F())
            result = F(result) & f.maydef & early
            if result != f.mustdef:
                f.mustdef = result
                changed = True

    for f in funcs:
        f.asked = {}                      # register given back -> (caller, site) that first asked for it
        f.hands = F()
        f.lost = set()                    # (site, register): read after that call, which leaves nothing meant in it

    # What is live before an instruction: registers really read (strong), and (register, end) pairs (weak):
    # its value only gets to be the function's own result `end`, or ("*") is what a call that gives the
    # register on some of its ways may leave there. A register that is weak for itself at the entry is
    # handed on: the function doesn't take it, it leaves it alone on that way.
    def through(f, site, ts, s, w, want):
        u, may, must, known = group_effect(ts)
        gives = {}
        for g in ts:
            ask = {r for r in (s | {q for q, o in w}) & g.maydef if r not in known}
            if g.seen:
                no = ask - g.seen[1] - told.get((f.id, "wants"), F()) - told.get((g.id, "gives"), F())
                for r in no:
                    g.refused.setdefault(r, set()).add((f, site))
                ask -= no
            for r in ask - g.out:
                g.asked.setdefault(r, (f, site))
            want[g] |= ask
            for t in f.past.get(g, ()):
                want[t] |= ask & t.maydef
            for r in ask:
                gives.setdefault(r, []).append(g)
        s2, w2 = set(u), set()
        for r, o in [(r, None) for r in s] + list(w):
            if r in known:
                if known[r][0] == "in":
                    w2.add((known[r][1], o)) if o else s2.add(known[r][1])
            elif r not in may:
                w2.add((r, o)) if o else s2.add(r)
            elif r in gives and not (r in must or r in u):
                w2.add((r, o or "*"))
        return s2, w2

    def readers(f, site, reg):
        """the instructions that read what the call at `site` leaves in reg: [(function, address)]"""
        out, seen, todo = [], set(), [(f, site)]
        while todo:
            h, at = todo.pop()
            if (h, at) in seen:
                continue
            seen.add((h, at))
            if at is None:
                ways, done = [(h.pc, 0)], {h.pc}
            else:
                b = next(b for b in h.blocks.values() if any(i.addr == at for i in b.ins))
                ways, done = [(b.pc, [i.addr for i in b.ins].index(at) + 1)], set()
            while ways:
                pc, k = ways.pop()
                b = h.blocks[pc]
                stop = False
                for i in b.ins[k:]:
                    if i.flow == CALL:
                        if is_bios(i):
                            u, d = bios_effect(i.target)
                            if reg in u:
                                out.append((h, i.addr))
                            if reg in d:
                                stop = True
                                break
                            continue
                        ts = h.calls.get(i.addr, ())
                        u, may, must, known = group_effect(ts)
                        todo += [(t, None) for t in ts if reg in t.uses]
                        if reg in must or known.get(reg, ("in", reg)) != ("in", reg):
                            stop = True
                            break
                        continue
                    if any(reg in u and (df or not pure) for df, u, pure in h.fx[i.addr]):
                        out.append((h, i.addr))
                    if any(reg in df for df, u, pure in h.fx[i.addr]):
                        stop = True
                        break
                if stop:
                    continue
                if b.term == "dispatch":
                    todo += [(t, None) for t in h.targets.get(b.ins[-1].addr, ()) if reg in t.uses]
                for k, t in enumerate(b.succ):
                    if k in b.tail:
                        if t < 0xE000:
                            todo += [(g, None) for g in tail_targets(h, b, k) if reg in g.uses]
                    elif t not in done:
                        done.add(t)
                        ways.append((t, 0))
        return out

    granted = Counter()
    settled = False
    while True:
        if settled:                       # again from nothing: what was asked for by something that no longer needs it is left out
            for f in funcs:
                f.out, f.uses = told.get((f.id, "gives"), F()) & f.maydef, F()
        changed = True
        while changed:
            changed = False
            want = defaultdict(set)
            for f in order:
                f.refused = {}
            for f in order:
                live = {pc: (F(), F()) for pc in f.blocks}
                again = True
                while again:
                    again = False
                    for pc in sorted(f.blocks, reverse=True):
                        b = f.blocks[pc]
                        s, w = set(), set()
                        own = {(r, r) for r in f.out}

                        def leave(ts, card=None):
                            if card:
                                u, dd = bios_effect(card)
                                return set(u), {q for q in own if q[0] not in dd}
                            return through(f, b.ins[-1].addr, ts, set(), own, want)
                        for k, t in enumerate(b.succ):
                            s1, w1 = live[t] if k not in b.tail else leave(None, t) if t >= 0xE000 else leave(tail_targets(f, b, k))
                            s |= s1
                            w |= w1
                        if b.term == "ret":
                            w |= own
                        elif b.term == "dispatch":
                            s, w = leave(f.targets.get(b.ins[-1].addr, ()))
                        for i in reversed(b.ins):
                            if i.flow == CALL:
                                if is_bios(i):
                                    u, dd = bios_effect(i.target)
                                    s, w = (s - dd) | u, {q for q in w if q[0] not in dd}
                                else:
                                    ts = f.calls.get(i.addr, ())
                                    s, w = through(f, i.addr, ts, s, w | own if any(t.twice for t in ts) else w, want)
                                continue
                            now, noww, kill = set(), set(), set()
                            move = i.mnemonic in SAVES or i.mnemonic in PULLS or i.mnemonic in ("PHP", "PLP", "TAX", "TAY", "TXA", "TYA", "SAX", "SAY", "SXY")
                            for df, u, pure in f.fx[i.addr]:
                                weak = [(r, o) for r, o in w if r in df]
                                if not pure or df & s:
                                    now |= u
                                elif weak and move and not any(r in "zn" for r, o in weak):
                                    noww |= {(q, o) for q in u for r, o in weak}
                                elif weak:
                                    now |= u
                                kill |= df
                            s = (s - kill) | now
                            w = {q for q in w if q[0] not in kill} | noww
                        s, w = F(s), F(q for q in w if q[0] not in s)
                        if (s, w) != live[pc]:
                            live[pc] = (s, w)
                            again = True
                s, w = live[f.pc]
                f.live = live
                n = (s | {r for r, o in w if o not in (r, "*") or o == "*" and (f.seen and r in f.seen[0] or r in told.get((f.id, "wants"), F()))}) & ALL - told.get((f.id, "ignores"), F())
                f.hands = F(r for r, o in w if r == o and r not in n) | (told.get((f.id, "ignores"), F()) & f.out - f.mustdef)
                if n != f.uses:
                    f.uses = n
                    changed = True
            for g, w in want.items():
                if not F(w) <= g.out:
                    g.out = g.out | F(w)
                    changed = True
        if settled:
            break
        # refused, but read by something that never ran: give it after all
        more = set()
        for g in funcs:
            for r, sites in g.refused.items():
                for f, site in sites:
                    if site not in f.ran_ins or any(at not in h.ran_ins for h, at in readers(f, site, r)):
                        more.add((g, r))
        # seen read after it, but by no caller known here (one that gets there by RTS, say): given as well
        unasked = [(g, F(g.seen[1] & g.maydef) - g.out - F(g.known)) for g in funcs if g.seen]
        unasked = [(g, rs) for g, rs in unasked if rs]
        for g, rs in unasked:
            g.out = g.out | rs
        if unasked:
            print("given, though no known caller asks:", len(unasked), file=sys.stderr)
        if not (more or unasked) or not grant:
            settled = True
            continue
        for g, r in more:
            g.seen = (g.seen[0], g.seen[1] | {r}, *g.seen[2:])
            granted[r] += 1
    for g in funcs:
        for r, sites in g.refused.items():
            for f, site in sites:
                f.lost.add((site, r))
    for f in funcs:
        del f.past
    decimal_modes(funcs)
    print("given although not seen:", dict(granted), file=sys.stderr)
    return funcs


def program():
    """The solved program, from work/decomp/program.pickle when neither the map nor this file is newer."""
    kept = WORK / "program.pickle"
    if kept.exists() and kept.stat().st_mtime > max((CONFIG / "registers.tsv").stat().st_mtime, (CONFIG / "not_code.tsv").stat().st_mtime, (WORK / "map.pickle").stat().st_mtime, Path(__file__).stat().st_mtime,
                                                          *((d / "insns.bin").stat().st_mtime for d in parts())):
        funcs, links = pickle.loads(kept.read_bytes())
    else:
        funcs = solve(load_functions())
        num = {f: n for n, f in enumerate(funcs)}
        links = []
        for f in funcs:                   # written as numbers: the web of functions is too deep to pickle
            links.append(({k: [num[g] for g in v] for k, v in f.calls.items()}, {k: [num[g] for g in v] for k, v in f.targets.items()},
                          {r: (num[g], site) for r, (g, site) in f.asked.items()},
                          {r: [(num[g], site) for g, site in v] for r, v in f.refused.items()}))
            f.calls = f.targets = f.asked = f.refused = f.below = None
        new = kept.with_suffix(f".{os.getpid()}")
        new.write_bytes(pickle.dumps((funcs, links), 4))
        new.replace(kept)
    for f, (calls, targets, asked, refused) in zip(funcs, links):
        f.calls = {k: {funcs[n] for n in v} for k, v in calls.items()}
        f.targets = {k: {funcs[n] for n in v} for k, v in targets.items()}
        f.asked = {r: (funcs[n], site) for r, (n, site) in asked.items()}
        f.refused = {r: [(funcs[n], site) for n, site in v] for r, v in refused.items()}
    return funcs


def write_effects(path):
    """effects.h for flow.h: what each opcode does to the registers"""
    bit = {r: 1 << n for n, r in enumerate(REGS)}
    mask = lambda rs: sum(bit[r] for r in rs)
    num = {r: n for n, r in enumerate(REGS)}
    rows = []
    for op in range(256):
        mn, md = OPCODES[op][:2] if OPCODES[op] else ("NOP", "imp")
        i = decode(lambda a: op if a == 0x4000 else 0, 0x4000)
        u, d = effect(i)
        k, r1, r2 = "PLAIN", 0, 0
        if mn in SAVES:
            k, r1, u = "PUSH", num[SAVES[mn]], ()
        elif mn in PULLS:
            k, r1 = "PULL", num[PULLS[mn]]
        elif mn in ("PHP", "PLP", "RTS", "RTI"):
            k, u = mn, ()
        elif mn in ("TAX", "TAY", "TXA", "TYA"):
            k, r1, r2, u = "MOVE", num[mn[2].lower()], num[mn[1].lower()], ()
        elif mn in ("SAX", "SAY", "SXY"):
            r1, r2 = {"SAX": (0, 1), "SAY": (0, 2), "SXY": (1, 2)}[mn]
            k, u = "SWAP", ()
        elif mn in ("JSR", "BSR"):
            k = "CALL"
        rows.append(f"    {{K_{k}, {r1}, {r2}, {mask(u)}, {mask(d)}}},   /* {op:02X} {mn} */")
    cards = [f"    {{K_PLAIN, 0, 0, {mask(BIOS[n][0]) if n in BIOS else 0}, {mask(BIOS[n][1]) if n in BIOS else 0}}}," for n in range(80)]
    text = ["/* written by program.py --effects */", "static const Effect effect_of[256] = {", *rows, "};",
            "static const Effect card_calls[80] = {", *cards, "};", ""]
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text("\n".join(text), newline="\n")


def write_entries(path):
    """where routines start, by bank and offset, for flow.h"""
    raw = pickle.loads((WORK / "map.pickle").read_bytes())
    m = bytearray(256 * 0x2000)
    for f in raw.values():
        for b in f["banks"]:
            m[b << 13 | f["pc"] & 0x1FFF] = 1
    Path(path).write_bytes(m)


def main():
    if "--effects" in sys.argv:
        return write_effects(WORK / "gen" / "effects.h")
    if "--entries" in sys.argv:
        return write_entries(WORK / "entries.bin")
    import time
    t = time.time()
    fs = program()
    print(f"{len(fs)} functions, {sum(len(f.places) for f in fs)} places, {sum(f.size for f in fs)} bytes, {time.time() - t:.1f} s")
    show = lambda s: "".join(r for r in REGS if r in s) or "-"
    print("takes", Counter(show(f.uses) for f in fs).most_common(24))
    print("gives", Counter(show(f.out) for f in fs).most_common(30))
    print("sites with no known target", sum(len(f.unknown) for f in fs), "in", sum(bool(f.unknown) for f in fs), "functions;",
          "e.g.", [(f.id, s if isinstance(s, tuple) else hex(s)) for f in fs if f.unknown for s in f.unknown][:12])
    print("known at exit", Counter((r, v) for f in fs for r, v in f.known.items()).most_common(14))
    ran = [f for f in fs if f.seen]
    print(len(ran), "functions seen running; takes more than was seen", Counter(show(f.uses - f.seen[0]) for f in ran).most_common(8),
          "less", Counter(show(f.seen[0] - f.uses) for f in ran).most_common(8))
    print("gives less than was seen", Counter(show(f.seen[1] - f.out) for f in ran).most_common(8))
    print("hands on", Counter(show(f.hands) for f in fs).most_common(9), "lost", Counter(r for f in fs for s, r in f.lost))
    print("kept, by what was seen", Counter(show(f.kept) for f in ran).most_common(5), "refused", sum(len(v) for f in fs for v in f.refused.values()),
          Counter(r for f in fs for r in f.refused))
    print("odd stacks", sum(bool(f.odd) for f in fs), Counter(o[0] for f in fs for o in f.odd))
    print("functions with address parameters", sum(bool(f.params) for f in fs), Counter(len(f.params) for f in fs if f.params).most_common(10))


if __name__ == "__main__":
    import program as itself              # so that what it saves is known to the others by its own name
    itself.main()
