"""Turns the game's functions into C: the starting point of every function in decomp/src, and what the
checker runs for those not written by hand yet.

    python decomp/tools/lift.py                 all of them into work/decomp/gen/lifted (never in the repo)
    python decomp/tools/lift.py 70_A313 ...     print those functions
    python decomp/tools/lift.py --port [DIR]    decomp/port: what the port needs to know about the functions in decomp/src

Registers become local variables, flags become conditions, what is pushed becomes locals, branches become
if/while. Each step keeps the meaning exactly: memory is written in the same order with the same values.

An expression is a tuple, its first item says what it is:
  k n         number                       v name    local variable
  m addr      byte of work RAM             ix base i byte of a work RAM array      zx z i   the same in zero page, wrapping
  rd e        byte at a 16-bit address, through the current banks                 ptr addr pointer kept in RAM
  io e        hardware register            mpr n     bank in window n              p n      address given by the place
  u8 e        low byte                     neg e     bit 7 of a byte, as a condition        not e
  + - & | ^ << >> == != < >= > <= and or   fn name args      pure helper
"""
import multiprocessing
import os
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
import scratch  # noqa: E402
from program import (BIOS, BRANCH, CALL, F, HALT, INDIRECT, JUMP, REGS, RET, bios_effect, group_effect, is_bios, program,  # noqa: E402
                     tail_targets)
from tracedata import ROOT, patiently, put, WORK  # noqa: E402

K = lambda n: ("k", n)
V = lambda s: ("v", s)
ZERO, ONE = K(0), K(1)
COMPARE = ("==", "!=", "<", ">=", ">", "<=")
OPPOSITE = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">"}
BINARY = ("+", "-", "&", "|", "^", "<<", ">>") + COMPARE + ("and", "or")


class Unsupported(Exception):
    pass


# ---- expressions ---------------------------------------------------------------------------------------

def kids(e):
    t = e[0]
    if t in BINARY:
        return e[1:3]
    if t in ("rd", "io", "u8", "neg", "not"):
        return e[1:2]
    if t in ("ix", "zx"):
        return e[2:3]
    if t == "fn":
        return e[2]
    if t == "call":
        return e[2]
    return ()


def rebuild(e, ks):
    t = e[0]
    if t in BINARY:
        return (t, *ks)
    if t in ("rd", "io", "u8", "neg", "not"):
        return (t, ks[0])
    if t in ("ix", "zx"):
        return (t, e[1], ks[0])
    if t in ("fn", "call"):
        return (t, e[1], tuple(ks), *e[3:])
    return e


def variables(e, out=None):
    out = [] if out is None else out
    if e[0] == "v":
        out.append(e[1])
    for q in kids(e):
        variables(q, out)
    return out


def swap(e, name, new):
    if e[0] == "v":
        return new if e[1] == name else e
    ks = kids(e)
    if not ks:
        return e
    n = [swap(q, name, new) for q in ks]
    return e if all(a is b for a, b in zip(n, ks)) else simple(rebuild(e, n))


WIDE = {}            # variable -> (lowest, highest) when it isn't a byte


def span(e):
    """(lowest, highest) value"""
    t = e[0]
    if t == "k":
        return e[1], e[1]
    if t == "v":
        return WIDE.get(e[1], (0, 255))
    if t in ("m", "ix", "zx", "rd", "io", "u8", "mpr"):
        if t == "u8":
            a, b = span(e[1])
            if a >= 0 and b <= 255:
                return a, b
        return 0, 255
    if t in ("ptr", "p"):
        return 0, 65535
    if t in COMPARE or t in ("not", "neg", "and", "or"):
        return 0, 1
    if t == "fn":
        return 0, 1 if e[1].endswith("carry") or e[1].endswith("overflow") else 255
    if t in ("call", "old", "lost"):
        return 0, 255
    (a, b), (c, d) = span(e[1]), span(e[2])
    if t == "+":
        return a + c, b + d
    if t == "-":
        return a - d, b - c
    if t == "&":
        return (0, min(b, d)) if a >= 0 and c >= 0 else (0, d if c >= 0 else b)
    if t in "|^":
        return 0, (1 << max(b, d, 1).bit_length()) - 1
    if t == "<<":
        return a << c, b << d
    if t == ">>":
        return a >> d, b >> c
    raise AssertionError(e)


def masked(e, m):
    """e as plain as it gets with only its bits in m counting"""
    t = e[0]
    if t == "k":
        return K(e[1] & m)
    if t == "u8":
        q = masked(e[1], m & 255)
        return q if span(q)[0] >= 0 and span(q)[1] <= 255 else ("u8", q) if q is not e[1] else e
    if t in ("|", "^"):
        ks = [masked(q, m) for q in e[1:]]
        return e if ks[0] is e[1] and ks[1] is e[2] else simple((t, *ks))
    if t in ("<<", ">>") and e[2][0] == "k" and span(e[1])[0] >= 0:
        n = m >> e[2][1] if t == "<<" else m << e[2][1]
        q = masked(e[1], n) if n else ZERO
        return e if q is e[1] else simple((t, q, e[2]))
    lo, hi = span(e)
    return ZERO if lo >= 0 and (1 << hi.bit_length()) - 1 & m == 0 else e


def simple(e):
    """an expression's plainer form, one level (its parts already are)"""
    t = e[0]
    if t == "u8":
        q = e[1]
        a, b = span(q)
        if a >= 0 and b <= 255:
            return q
        if q[0] == "k":
            return K(q[1] & 255)
        if q[0] in ("+", "-", "<<") and any(k[0] == "u8" for k in q[1:]):
            n = (q[0], q[1][1] if q[1][0] == "u8" else q[1], q[2][1] if q[2][0] == "u8" and q[0] != "<<" else q[2])
            return simple(("u8", simple(n)))
        if q[0] in ("&", "|", "^") and any(k[0] == "u8" for k in q[1:]):
            return simple(("u8", (q[0], *(k[1] if k[0] == "u8" else k for k in q[1:]))))
        return e
    if t == "not":
        q = e[1]
        if q[0] in OPPOSITE:
            return (OPPOSITE[q[0]], q[1], q[2])
        if q[0] == "not":
            return q[1]
        if q[0] == "k":
            return K(0 if q[1] else 1)
        if q[0] in ("and", "or"):
            return ("or" if q[0] == "and" else "and", simple(("not", q[1])), simple(("not", q[2])))
        return e
    if t == "neg":
        q = e[1]
        if q[0] == "k":
            return K(q[1] >> 7 & 1)
        if q[0] == "&" and q[2][0] == "k":
            return ("!=", q, ZERO) if q[2][1] == 0x80 else ZERO if not q[2][1] & 0x80 else simple(("neg", q[1]))
        return e
    if t == "ix" and e[2][0] == "k":
        return ("m", e[1] + e[2][1])
    if t == "ix" and e[2][0] == "+" and e[2][2][0] == "k" and span(e[2])[1] < 256:
        return ("ix", e[1] + e[2][2][1], e[2][1])
    if t == "zx" and e[2][0] == "k":
        return ("m", 0x2000 | (e[1] + e[2][1]) & 255)
    if t not in BINARY:
        return e
    a, b = e[1], e[2]
    if a[0] == "k" and b[0] == "k":
        x, y = a[1], b[1]
        return K(int({"+": x + y, "-": x - y, "&": x & y, "|": x | y, "^": x ^ y, "<<": x << y, ">>": x >> y, "==": x == y, "!=": x != y,
                      "<": x < y, ">=": x >= y, ">": x > y, "<=": x <= y, "and": x and y, "or": x or y}[t]))
    if t in ("+", "&", "|", "^", "==", "!=") and a[0] == "k":
        a, b = b, a
        e = (t, a, b)
    if t in ("+", "-", "|", "^", "<<", ">>") and b == ZERO:
        return a
    if t == "+" and b[0] == "k" and a[0] in "+-" and a[2][0] == "k":
        n = b[1] + (a[2][1] if a[0] == "+" else -a[2][1])
        return simple(("+", a[1], K(n)) if n >= 0 else ("-", a[1], K(-n)))
    if t == "-" and b[0] == "k" and a[0] in "+-" and a[2][0] == "k":
        n = -b[1] + (a[2][1] if a[0] == "+" else -a[2][1])
        return simple(("+", a[1], K(n)) if n >= 0 else ("-", a[1], K(-n)))
    if t in ("<<", ">>") and b[0] == "k" and a[0] == t and a[2][0] == "k":
        return simple((t, a[1], K(a[2][1] + b[1])))
    if t == ">>" and b[0] == "k" and a[0] == "k":
        return K(a[1] >> b[1])
    if t == "&" and b[0] == "k":
        if a[0] == "&" and a[2][0] == "k":
            return simple(("&", a[1], K(a[2][1] & b[1])))
        lo, hi = span(a)
        if b[1] == 0:
            return ZERO
        q = masked(a, b[1]) if lo >= 0 else a
        if q is not a and q != a:
            return simple(("&", q, b))
        if lo >= 0 and hi & ~b[1] == 0 and hi == (1 << hi.bit_length()) - 1:
            return a
        if a[0] == "u8" and b[1] <= 255:
            return simple(("&", a[1], b)) if span(a[1])[0] >= 0 else e
    if t in ("==", "!="):
        if b == ZERO:
            if span(a) == (0, 1) and a[0] != "v":
                return a if t == "!=" else simple(("not", a))
            if a[0] == "u8" and a[1][0] == "-":
                lo, hi = span(a[1])
                if lo >= -255 and hi <= 255:
                    return simple((t, a[1][1], a[1][2]))
            if a[0] == "u8" and a[1][0] == "+" and a[1][2][0] == "k" and span(a[1][1])[1] <= 255 and 0 < a[1][2][1] <= 255:
                return (t, a[1][1], K(256 - a[1][2][1]))
            if a[0] == "-" and a[2][0] == "k":
                return simple((t, a[1], a[2]))
            if a[0] == "^":
                return simple((t, a[1], a[2]))
            if a[0] == "<<":
                pass
    if t == ">=" and b == ZERO and span(a)[0] >= 0:
        return ONE
    if t == "<" and b == ZERO and span(a)[0] >= 0:
        return ZERO
    if t == ">=" and b == ONE and span(a)[0] >= 0:
        return simple(("!=", a, ZERO))
    if t == "<" and b == ONE and span(a)[0] >= 0:
        return simple(("==", a, ZERO))
    if t in ("and", "or"):
        # a == n || a < n, and the like
        pair = {a[0], b[0]}
        if a[0] in COMPARE and b[0] in COMPARE and a[1:] == b[1:]:
            if t == "or" and pair in ({"==", "<"}, {"==", ">"}, {"==", "<="}, {"==", ">="}):
                return ("<=" if pair & {"<", "<="} else ">=", a[1], a[2])
            if t == "and" and pair in ({"!=", "<="}, {"!=", ">="}, {"!=", "<"}, {"!=", ">"}):
                return ("<" if pair & {"<", "<="} else ">", a[1], a[2])
    return e


def tidy(e):
    ks = kids(e)
    return simple(rebuild(e, [tidy(q) for q in ks])) if ks else simple(e)


def reads(e, out=None):
    """memory an expression reads"""
    out = [] if out is None else out
    if e[0] in ("m", "ix", "zx", "rd", "ptr", "io", "mpr", "call"):
        out.append(e)
    for q in kids(e):
        reads(q, out)
    return out


SLOTS = 0x58         # objects: arrays of 88


def may_touch(r, w):
    """may writing w change what r reads?"""
    if r[0] == "call" or w[0] == "call":
        return True
    if (r[0] == "io") or (w[0] == "io"):
        return r[0] == w[0]
    if r[0] == "mpr" or w[0] == "mpr":
        return r[0] == w[0]
    if r[0] == "rd" and r[1][0] in ("k", "+") and _table(r[1]):
        return w[0] == "rd"
    if r[0] == "rd" or w[0] == "rd":
        return True
    if r[0] == "ptr":
        return may_touch(("m", r[1]), w) or may_touch(("m", r[1] + 1), w)

    def extent(q):
        return (q[1], q[1]) if q[0] == "m" else (0x2000, 0x20FF) if q[0] == "zx" else (q[1], q[1] + SLOTS - 1) if q[1] >= 0x2600 else (q[1], q[1] + 255)
    (a, b), (c, d) = extent(r), extent(w)
    return a <= d and c <= b


def _table(e):
    """an address inside a table of the game's data: a fixed base of $4000 or more"""
    while e[0] == "+":
        if e[2][0] in ("k", "p") and (e[2][0] == "p" or e[2][1] >= 0x4000):
            return True
        e = e[1]
    return e[0] == "p" or e[0] == "k" and e[1] >= 0x4000


# ---- instructions to statements --------------------------------------------------------------------------
# ("set", variable, e)   ("put", place, e)   ("do", helper, [e])
# ("call", [(register, variable)], target, [e], registers it may leave alone: their variables keep what they had)
#
# ("lost", r) is what a call leaves in a register that nobody means to read; ("old", r) what the caller had in a
# register the function hands on on some of its ways, ("same",) returning just that.

class Lift:
    def __init__(self, f):
        self.f = f
        self.temps = 0
        self.wide = {}
        self.unknown = []
        if any(o[0] != "exit" for o in f.odd) or f.odd and any(i.mnemonic in ("PHP", "PLP", "TSX") for i in f.ins.values()):
            raise Unsupported("stack: " + ", ".join(sorted({o[0] for o in f.odd})))
        self.facts()
        self.blocks = {}
        for pc, b in f.blocks.items():
            self.block(b)
        self.entry = f.pc
        self.optimize()

    def temp(self, lo=0, hi=255):
        self.temps += 1
        n = f"t{self.temps}"
        if lo < 0 or hi > 255:
            self.wide[n] = WIDE[n] = (lo, hi)
        return n

    def facts(self):
        """carry (0, 1 or None: not known) and decimal mode before each block"""
        f = self.f
        adds = any(i.mnemonic in ("ADC", "SBC") for i in f.ins.values())
        if adds and len(f.decimal) > 1:
            raise Unsupported("in decimal mode and not")
        IN = {f.pc: (None, max(f.decimal) if adds else 0)}
        todo = [f.pc]
        self.carry = {}
        while todo:
            pc = todo.pop()
            c, d = IN[pc]
            b = f.blocks[pc]
            for i in b.ins:
                self.carry[i.addr] = (c, d)
                mn = i.mnemonic
                if mn == "CLC":
                    c = 0
                elif mn == "SEC":
                    c = 1
                elif mn == "SED":
                    d = 1
                elif mn == "CLD":
                    d = 0
                elif i.flow == CALL:
                    if is_bios(i):
                        may, known = bios_effect(i.target)[1], {}
                    else:
                        _, may, _, known = group_effect(f.calls.get(i.addr, ()))
                    after = f.decimal_after.get(i.addr, ())
                    if len(after) == 1 and adds:
                        d = next(iter(after))
                    elif adds and len(after) > 1:
                        raise Unsupported("decimal mode after a call")
                    if "c" in may:
                        k = known.get("c")
                        c = k[1] if k and k[0] == "k" else None
                elif any("c" in df for df, u, p in f.fx[i.addr]):
                    c = None
            for k, t in enumerate(b.succ):
                if k in b.tail:
                    continue
                n = c
                last = b.ins[-1].mnemonic
                if last in ("BCS", "BCC"):
                    n = 1 if (last == "BCS") == (k == 0) else 0
                if t not in IN:
                    IN[t] = (n, d)
                    todo.append(t)
                else:
                    if IN[t][1] != d:
                        raise Unsupported("decimal mode differs")
                    if IN[t][0] is not None and IN[t][0] != n:
                        IN[t] = (None, d)
                        todo.append(t)
        self.reached = set(IN)

    def at(self, i, base, idx=None):
        f = self.f
        if i.addr in f.varies:
            e = ("p", *f.varies[i.addr])
            return ("rd", e if idx is None else ("+", idx, e))
        if base < 0x2000 or base >= 0xE000 and base < 0x10000 and False:
            return ("io", K(base) if idx is None else ("+", idx, K(base)))
        if base < 0x4000:
            return ("m", base) if idx is None else ("ix", base, idx)
        return ("rd", K(base) if idx is None else ("+", idx, K(base)))

    def place(self, i):
        o, md = i.operands, i.mode
        x, y = V("x"), V("y")
        if md in ("imzp", "imzpx", "imab", "imabx"):
            o = o[1:]
            md = {"imzp": "zp", "imzpx": "zpx", "imab": "abs", "imabx": "abx"}[md]
        if md == "imm":
            return K(o[0])
        if md in ("zp", "zpr"):
            return ("m", 0x2000 | o[0])
        if md == "zpx":
            return ("zx", o[0], x)
        if md == "zpy":
            return ("zx", o[0], y)
        if md == "abs":
            return self.at(i, o[0])
        if md == "abx":
            return self.at(i, o[0], x)
        if md == "aby":
            return self.at(i, o[0], y)
        if md == "izy":
            return ("rd", ("+", ("ptr", 0x2000 | o[0]), y))
        if md == "izp":
            return ("rd", ("ptr", 0x2000 | o[0]))
        if md == "izx":
            return ("rd", ("|", ("zx", o[0], x), ("<<", ("zx", o[0] + 1 & 255, x), K(8))))
        raise Unsupported(f"{i.mnemonic} {md}")

    def block(self, b):
        self.out = out = []
        self.pieces = []
        f = self.f
        for i in b.ins:
            if i.flow in (RET, HALT, INDIRECT, JUMP, BRANCH):
                break
            if i.flow == CALL:
                self.call(i)
                if any(t.twice for t in f.calls.get(i.addr, ())):
                    if f.depth[i.addr] != 0:
                        raise Unsupported("a call that may return twice, with more on the stack")
                    # its own caller returns too: the block ends here, another goes on
                    here, rest = ("call", i.addr), ("after", i.addr)
                    self.blocks[here] = [[], ["ret", self.results(ZERO)]]
                    self.pieces.append((out, ["if", V("leave"), here, rest], rest))
                    self.out = out = []
            else:
                self.one(i)
        last = b.ins[-1]
        term = None
        if b.term == "if":
            mn = last.mnemonic
            if mn[:3] in ("BBR", "BBS"):
                cond = ("==" if mn[2] == "R" else "!=", ("&", self.place(last), K(1 << int(mn[3]))), ZERO)
            else:
                r, yes = {"BEQ": ("z", 1), "BNE": ("z", 0), "BCS": ("c", 1), "BCC": ("c", 0), "BMI": ("n", 1), "BPL": ("n", 0), "BVS": ("v", 1),
                          "BVC": ("v", 0)}[mn]
                cond = V(r) if yes else ("not", V(r))
                if r == "c" and self.carry[last.addr][0] is not None:
                    cond = K(self.carry[last.addr][0] == yes)
            term = ["if", cond, *b.succ]
        elif b.term == "goto":
            term = ["goto", *b.succ]
        elif b.term in ("ret", "rti"):
            term = ["ret", self.results(K(int(self.f.depth[last.addr] < 0)))]
        elif b.term == "halt":
            raise Unsupported("BRK")
        elif b.term == "dispatch":
            term = self.dispatch(b, last)
        for k, t in b.tail.items():
            # leaving into another function: a block of its own that calls it and returns
            n = ("tail", last.addr, t)
            if n not in self.blocks:
                self.out = []
                ts = ()
                if t >= 0xE000:
                    self.bios(t)
                else:
                    ts = tail_targets(f, b, k)
                    self.reach(last, t, ts, n)
                self.blocks[n] = [self.out, ["ret", self.results(self.also(ts, last))]]
            term[k + (2 if term[0] == "if" else 1)] = n
        name = b.pc
        for o, t, rest in self.pieces:
            self.blocks[name] = [o, t]
            name = rest
        self.blocks[name] = [out, term]

    def results(self, twice=ZERO):
        """what a return gives; the last one, for a function that may return twice: does it?"""
        return tuple(("v", r) for r in REGS if r in self.f.out) + ((twice,) if self.f.twice else ())

    def also(self, ts, last):
        """after ending in one of ts: does this function return twice?"""
        if self.f.depth[last.addr] < 0:
            if any(t.twice for t in ts):
                raise Unsupported("returns three times")
            return ONE
        return V("leave") if any(t.twice for t in ts) else ZERO

    def bios(self, t):
        n = (t - 0xE000) // 3
        u, d = bios_effect(t)
        self.out.append(("call", [(r, r) for r in REGS if r in d], ("card", n), tuple(V(r) for r in REGS if r in u), ()))

    def call(self, i):
        if is_bios(i):
            return self.bios(i.target)
        if i.target is None:
            raise Unsupported("BSR")
        self.reach(i, i.target, self.f.calls.get(i.addr, ()), i.addr)

    def reach(self, i, target, ts, site):
        """a call (or a jump, as a call and a return) to address `target`, which is one of ts"""
        u, may, must, known = group_effect(ts)
        gives = F().union(*(t.out for t in ts)) - F(known)
        f = self.f
        if len(ts) == 1 and site in f.passes:
            how = ("function", next(iter(ts)), tuple(f.passes[site]))
        else:
            how = ("at", f.address.get(site, K(target)), u, gives)
        res = [(r, r) for r in REGS if r in gives] + ([("leave", "leave")] if any(t.twice for t in ts) else [])
        self.out.append(("call", res, how, tuple(V(r) for r in REGS if r in u), tuple(gives - must - u)))
        self.after(may, gives, known)

    def after(self, may, gives, known):
        old = {}
        for r, k in known.items():
            if k[0] == "in" and k[1] != r:
                t = self.temp()
                self.out.insert(-1, ("set", t, V(k[1])))
                old[r] = V(t)
        for r in REGS:
            if r in gives or r not in may:
                continue
            k = known.get(r)
            if k is None:
                self.out.append(("set", r, ("lost", r)))
            elif k[0] == "k":
                self.out.append(("set", r, K(k[1])))
            elif k[0] == "m":
                self.out.append(("set", r, ("m", k[1])))
            elif r in old:
                self.out.append(("set", r, old[r]))

    def dispatch(self, b, last):
        f = self.f
        ts = f.targets.get(last.addr, ())
        if last.mnemonic == "JSR":                # the table comes right after this call
            if len({p[0] for p in f.places}) > 1:
                raise Unsupported("a table after a call, in several places")
            t = self.temp()
            self.out += [("set", t, ("u8", ("<<", V("a"), ONE))), ("set", "c", (">>", V("a"), K(7))), ("set", "x", ("u8", ("+", V(t), ONE))), ("set", "a", ("lost", "a"))]
            e = lambda n: ("rd", ("+", V(t), K(last.next_addr + n)))
            to = ("|", e(0), ("<<", e(1), K(8)))
        elif last.mode == "ind" and 0x2000 <= last.operands[0] < 0x4000:
            to = ("ptr", last.operands[0])
        elif last.mode == "ind":
            to = ("|", ("rd", K(last.operands[0])), ("<<", ("rd", K(last.operands[0] + 1)), K(8)))
        else:
            e = self.at(last, last.operands[0], V("x"))
            hi = (e[0], ("+", e[1], ONE)) if e[0] == "rd" else ("ix", e[1] + 1, e[2])
            to = ("|", e, ("<<", hi, K(8)))
        if ts:
            u, may, must, known = group_effect(ts)
        else:
            u, may, must, known = F("axyc"), F(), F(), {}
        gives = F().union(*(t.out for t in ts)) - F(known) if ts else F()
        res = [(r, r) for r in REGS if r in gives] + ([("leave", "leave")] if any(t.twice for t in ts) else [])
        self.out.append(("call", res, ("at", to, u, gives), tuple(V(r) for r in REGS if r in u),
                         tuple(gives - must - u)))
        self.after(may, gives, known)
        return ["ret", self.results(self.also(ts, last))]

    def flags(self, e):
        self.out.append(("set", "z", ("==", e, ZERO)))
        self.out.append(("set", "n", ("neg", e)))

    def one(self, i):
        mn, md, out = i.mnemonic, i.mode, self.out
        S = lambda v, e: out.append(("set", v, e))
        a, x, y, c = V("a"), V("x"), V("y"), V("c")
        ck, dec = self.carry[i.addr]
        if i.addr in (self.f.unused_carry or ()):
            ck = 0
        cin = c if ck is None else K(ck)
        d = self.f.depth[i.addr]
        if mn in ("LDA", "LDX", "LDY", "CLA", "CLX", "CLY"):
            r = mn[2].lower()
            S(r, self.place(i) if mn[0] == "L" else ZERO)
            if mn[0] == "L":
                self.flags(V(r))
        elif mn in ("STA", "STX", "STY", "STZ"):
            out.append(("put", self.place(i), ZERO if mn == "STZ" else V(mn[2].lower())))
        elif mn in ("TAX", "TAY", "TXA", "TYA"):
            S(mn[2].lower(), V(mn[1].lower()))
            self.flags(V(mn[2].lower()))
        elif mn in ("INX", "INY", "DEX", "DEY") or mn in ("INC", "DEC") and md == "acc":
            r = mn[2].lower() if mn[2] in "XY" else "a"
            S(r, ("u8", ("+" if mn[0] == "I" else "-", V(r), ONE)))
            self.flags(V(r))
        elif mn in ("INC", "DEC"):
            L = self.place(i)
            out.append(("put", L, ("u8", ("+" if mn[0] == "I" else "-", L, ONE))))
            self.flags(L)
        elif mn in ("AND", "ORA", "EOR"):
            S("a", ({"AND": "&", "ORA": "|", "EOR": "^"}[mn], a, self.place(i)))
            self.flags(a)
        elif mn in ("ADC", "SBC") and dec:
            t = self.temp()
            t2 = self.temp()
            S(t, self.place(i))
            k = "bcd_add" if mn == "ADC" else "bcd_sub"
            S(t2, ("fn", k + "_carry", (a, V(t), cin)))
            S("a", ("fn", k, (a, V(t), cin)))
            S("c", V(t2))
            self.flags(a)
        elif mn == "ADC":
            t, m = self.temp(0, 511), self.temp()
            S(m, self.place(i))
            S(t, ("+", ("+", a, V(m)), cin))
            S("v", ("fn", "add_overflow", (a, V(m), ("u8", V(t)))))
            S("a", ("u8", V(t)))
            S("c", (">>", V(t), K(8)))
            self.flags(a)
        elif mn == "SBC":
            m = self.temp()
            S(m, self.place(i))
            t = self.temp()
            if ck == 1:
                S("c", (">=", a, V(m)))
                S(t, ("u8", ("-", a, V(m))))
            else:
                r = self.temp(-256, 255)
                S(r, ("-", ("-", a, V(m)), ("not", c) if ck is None else ONE))
                S("c", (">=", V(r), ZERO))
                S(t, ("u8", V(r)))
            S("v", ("fn", "sub_overflow", (a, V(m), V(t))))
            S("a", V(t))
            self.flags(a)
        elif mn in ("CMP", "CPX", "CPY"):
            r = V({"CMP": "a", "CPX": "x", "CPY": "y"}[mn])
            m = self.temp()
            S(m, self.place(i))
            S("c", (">=", r, V(m)))
            S("z", ("==", r, V(m)))
            S("n", ("neg", ("u8", ("-", r, V(m)))))
        elif mn in ("ASL", "LSR", "ROL", "ROR"):
            L = a if md == "acc" else self.place(i)
            old = cin
            if mn[0] == "R" and ck is None:
                t = self.temp()
                S(t, c)
                old = V(t)
            left = mn in ("ASL", "ROL")
            S("c", (">>", L, K(7)) if left else ("&", L, ONE))
            e = ("<<", L, ONE) if left else (">>", L, ONE)
            if mn == "ROL":
                e = ("|", e, old)
            if mn == "ROR":
                e = ("|", e, ("<<", old, K(7)))
            if md == "acc":
                S("a", ("u8", e))
            else:
                out.append(("put", L, ("u8", e)))
            self.flags(L)
        elif mn in ("BIT", "TST", "TSB", "TRB"):
            t = self.temp()
            L = self.place(i)
            S(t, L)
            m = K(i.operands[0]) if mn == "TST" else a
            S("z", ("==", ("&", V(t), m), ZERO))
            S("n", ("neg", V(t)))
            S("v", ("!=", ("&", V(t), K(0x40)), ZERO))
            if mn == "TSB":
                out.append(("put", L, ("|", L, a)))
            if mn == "TRB":
                out.append(("put", L, ("&", L, ("^", a, K(255)))))
        elif mn[:3] in ("RMB", "SMB"):
            L, k = self.place(i), 1 << int(mn[3])
            out.append(("put", L, ("&", L, K(255 - k)) if mn[0] == "R" else ("|", L, K(k))))
        elif mn in ("CLC", "SEC"):
            S("c", K(int(mn == "SEC")))
        elif mn == "CLV":
            S("v", ZERO)
        elif mn in ("CLD", "SED", "NOP", "CSH"):
            pass
        elif mn == "CSL":
            out.append(("do", "cpu_slow", ()))
        elif mn in ("SEI", "CLI"):
            out.append(("do", "irq_off" if mn == "SEI" else "irq_on", ()))
        elif mn in ("PHA", "PHX", "PHY") and self.f.odd:
            out.append(("do", "push", (V(mn[2].lower()),)))
        elif mn in ("PLA", "PLX", "PLY") and self.f.odd:
            r = mn[2].lower()
            out.append(("call", [("a", r)], ("helper", "pull"), (), ()))
            self.flags(V(r))
        elif mn in ("PHA", "PHX", "PHY"):
            S(f"s{d}", V(mn[2].lower()))
        elif mn in ("PLA", "PLX", "PLY"):
            r = mn[2].lower()
            S(r, V(f"s{d - 1}"))
            self.flags(V(r))
        elif mn == "PHP":
            for r in "cznv":
                S(f"s{d}{r}", cin if r == "c" else V(r))
        elif mn == "PLP":
            for r in "cznv":
                S(r, V(f"s{d - 1}{r}"))
        elif mn in ("SAX", "SAY", "SXY"):
            p, q = {"SAX": "ax", "SAY": "ay", "SXY": "xy"}[mn]
            t = self.temp()
            S(t, V(p))
            S(p, V(q))
            S(q, V(t))
        elif mn == "TAM":
            for k in range(8):
                if i.operands[0] >> k & 1:
                    out.append(("put", ("mpr", k), a))
        elif mn == "TMA":
            ks = [k for k in range(8) if i.operands[0] >> k & 1]
            if len(ks) != 1:
                raise Unsupported("TMA of several")
            S("a", ("mpr", ks[0]))
        elif mn in ("ST0", "ST1", "ST2"):
            out.append(("put", ("io", K(0 if mn == "ST0" else int(mn[2]) + 1)), K(i.operands[0])))
        elif md == "blk":
            out.append(("do", mn.lower(), tuple(K(o) for o in i.operands)))
        else:
            raise Unsupported(f"{mn} {md}")

    # ---- making it plain ---------------------------------------------------------------------------------

    def preds(self):
        p = defaultdict(list)
        for n, (st, t) in self.blocks.items():
            for s in self.succ(t):
                p[s].append(n)
        return p

    @staticmethod
    def succ(t):
        return t[2:4] if t[0] == "if" else t[1:2] if t[0] == "goto" else []

    @staticmethod
    def uses(s):
        """variables a statement (or a block's end) reads"""
        k = s[0]
        if k == "set":
            return variables(s[2])
        if k == "put":
            return variables(s[2]) + sum((variables(q) for q in kids(s[1])), [])
        if k in ("do", "ret"):
            return sum((variables(e) for e in (s[2] if k == "do" else s[1])), [])
        if k == "call":
            return sum((variables(e) for e in s[3]), []) + (variables(s[2][1]) if s[2][0] == "at" else []) + \
                [v for r, v in s[1] if v and r in s[4]]
        if k == "if":
            return variables(s[1])
        return []

    @staticmethod
    def sets(s):
        return [s[1]] if s[0] == "set" else [v for r, v in s[1]] if s[0] == "call" else []

    @staticmethod
    def change(s, fn):
        """the statement with fn applied to its expressions"""
        k = s[0]
        if k == "set":
            return ("set", s[1], fn(s[2]))
        if k == "put":
            ks = kids(s[1])
            return ("put", simple(rebuild(s[1], [fn(q) for q in ks])) if ks else s[1], fn(s[2]))
        if k == "do":
            return ("do", s[1], tuple(fn(e) for e in s[2]))
        if k == "ret":
            return ["ret", tuple(fn(e) for e in s[1])]
        if k == "call":
            return ("call", s[1], ("at", fn(s[2][1]), *s[2][2:]) if s[2][0] == "at" else s[2], tuple(fn(e) for e in s[3]), s[4])
        if k == "if":
            return ["if", fn(s[1]), *s[2:]]
        return s

    def reachable(self):
        seen, todo = {self.entry}, [self.entry]
        while todo:
            t = self.blocks[todo.pop()][1]
            if t[0] == "if" and t[1][0] == "k":
                t[:] = ["goto", t[2] if t[1][1] else t[3]]
            if t[0] == "if" and t[2] == t[3]:
                t[:] = ["goto", t[2]]
            for s in self.succ(t):
                if s not in seen:
                    seen.add(s)
                    todo.append(s)
        self.blocks = {n: b for n, b in self.blocks.items() if n in seen}

    def drop_dead(self):
        live = {n: frozenset() for n in self.blocks}
        order = list(self.blocks)[::-1]
        changed = True
        while changed:
            changed = False
            for n in order:
                st, t = self.blocks[n]
                s = set().union(*(live[q] for q in self.succ(t))) if self.succ(t) else set()
                s |= set(self.uses(t))
                for q in reversed(st):
                    d = self.sets(q)
                    if q[0] == "set" and q[1] not in s and not any(r[0] in ("io", "call") for r in reads(q[2])):
                        continue
                    s -= set(d)
                    s |= set(self.uses(q))
                if frozenset(s) != live[n]:
                    live[n] = frozenset(s)
                    changed = True
        gone = 0
        for n in self.blocks:
            st, t = self.blocks[n]
            s = set().union(*(live[q] for q in self.succ(t))) if self.succ(t) else set()
            s |= set(self.uses(t))
            keep = []
            for q in reversed(st):
                if q[0] == "set" and q[1] not in s:
                    if any(r[0] == "io" for r in reads(q[2])):
                        keep.append(("do", "io_read", (reads(q[2])[0][1],)))
                    gone += 1
                    continue
                if q[0] == "call" and any(v is not None and v not in s for r, v in q[1]):
                    q = ("call", [(r, v if v in s else None) for r, v in q[1]], q[2], q[3], q[4])
                s -= {v for v in self.sets(q)}
                s |= set(self.uses(q))
                keep.append(q)
            self.blocks[n][0] = keep[::-1]
        self.live = live
        return gone

    def webs(self):
        """each separate use of a register gets a variable of its own"""
        defs = {}                                     # definition number -> variable
        OUT, IN = {}, {n: defaultdict(set) for n in self.blocks}
        entry = {}
        if any(self.entry in self.succ(t) for st, t in self.blocks.values()):
            self.blocks["start"] = [[], ["goto", self.entry]]      # it goes back to its first block
            self.live["start"] = self.live[self.entry]
            self.entry = "start"
            IN["start"] = defaultdict(set)
        first = self.blocks[self.entry][0]
        for r in sorted(self.live[self.entry] - self.f.uses):
            first.insert(0, ("set", r, ("old", r) if r in self.f.hands else ("lost", r)))
        olds = {}
        for r in sorted(self.live[self.entry] & self.f.uses):
            entry[r] = len(defs)
            defs[entry[r]] = r
            IN[self.entry][r].add(entry[r])
        number = {}
        for n, (st, t) in self.blocks.items():
            for k, q in enumerate(st):
                for v in self.sets(q):
                    if v is not None:
                        if q[0] == "set" and q[2] == ("old", v):
                            olds[v] = len(defs)
                        number[n, k, v] = len(defs)
                        defs[len(defs)] = v
        preds = self.preds()
        changed = True
        while changed:
            changed = False
            for n, (st, t) in self.blocks.items():
                cur = {v: set(s) for v, s in IN[n].items()}
                for k, q in enumerate(st):
                    for v in self.sets(q):
                        if v is not None:
                            cur[v] = {number[n, k, v]}
                for s in self.succ(t):
                    for v in self.live[s]:
                        new = cur.get(v, set()) - IN[s][v]
                        if new:
                            IN[s][v] |= new
                            changed = True
        up = list(range(len(defs)))

        def find(i):
            while up[i] != i:
                up[i] = up[up[i]]
                i = up[i]
            return i
        spots = []
        for n, (st, t) in self.blocks.items():
            cur = {v: set(s) for v, s in IN[n].items()}
            for k, q in enumerate(st + [t]):
                if q[0] == "ret":
                    t = q = self.blocks[n][1] = ["ret", tuple(("same",) if e[0] == "v" and e[1] in olds and cur.get(e[1]) == {olds[e[1]]} else e for e in q[1])]
                for v in self.uses(q):
                    ds = list(cur.get(v, ()))
                    if not ds:
                        raise Unsupported(f"{v} is not set")
                    for d in ds[1:]:
                        up[find(d)] = find(ds[0])
                    spots.append((n, k, v, ds[0]))
                for v in self.sets(q):
                    if v is not None:
                        if q[0] == "call" and dict((b, a) for a, b in q[1])[v] in q[4]:
                            up[find(number[n, k, v])] = find(next(iter(cur[v])))
                        cur[v] = {number[n, k, v]}
        name, count = {}, Counter(self.f.uses)
        for r, d in entry.items():
            name[find(d)] = r
        for d in defs:
            w = find(d)
            if w not in name:
                base = defs[w]
                count[base] += 1
                name[w] = base if count[base] == 1 else f"{base}_{count[base]}"
                if base in self.wide:
                    WIDE[name[w]] = self.wide[name[w]] = self.wide[base]
        at = defaultdict(dict)
        for n, k, v, d in spots:
            at[n, k][v] = name[find(d)]
        for n, (st, t) in self.blocks.items():
            new = []
            for k, q in enumerate(st + [t]):
                m = at.get((n, k), {})
                q = self.change(q, lambda e: self.rename(e, m)) if m else q
                if q[0] == "set":
                    q = ("set", name[find(number[n, k, q[1]])], q[2])
                elif q[0] == "call":
                    q = ("call", [(r, None if v is None else name[find(number[n, k, v])]) for r, v in q[1]], q[2], q[3], q[4])
                new.append(q)
            self.blocks[n] = [new[:-1], new[-1]]
        self.params = [r for r in REGS if r in entry]

    def rename(self, e, m):
        if e[0] == "v":
            return V(m.get(e[1], e[1]))
        ks = kids(e)
        return rebuild(e, [self.rename(q, m) for q in ks]) if ks else e

    @staticmethod
    def blocks_move(e_vars, e_reads, s):
        """can't an expression with those variables and reads be worked out after s instead of before it?"""
        for v in Lift.sets(s):
            if v in e_vars:
                return True
        k = s[0]
        if k == "set":
            rs = reads(s[2])
            if any(r[0] == "io" for r in e_reads):
                return any(r[0] in ("io", "call") for r in rs)
            return any(r[0] == "call" for r in rs) and bool(e_reads)
        if k == "put":
            if any(may_touch(r, s[1]) for r in e_reads):
                return True
            return any(r[0] == "io" for r in e_reads) and any(r[0] == "io" for r in reads(s[2]) + reads(s[1]))
        if k in ("do", "call"):
            return bool(e_reads)
        return False

    def inline(self):
        """puts what is only a step on the way into the expression that uses it"""
        changed = False
        where, ways = defaultdict(list), defaultdict(list)
        for n, (st, t) in self.blocks.items():
            for k, q in enumerate(st + [t]):
                for v in self.uses(q):
                    ways[v].append((n, k))
                for v in self.sets(q):
                    where[v].append((n, k))
        preds = self.preds()
        for v, ds in where.items():
            if len(ds) != 1 or v in self.params or not ways[v]:
                continue
            n, k = ds[0]
            q = self.blocks[n][0][k]
            if q[0] != "set" or q[1] != v:
                continue
            e = q[2]
            if e[0] == "old":
                continue
            rs = reads(e)
            many = len(ways[v]) > 1
            if many and not (e[0] in ("k", "v", "lost") or v[0] in "zncv" and not any(r[0] in ("io", "call") for r in rs)
                             or v[0] == "t" and e[0] in ("m", "ix", "rd", "ptr")):
                continue
            es = set(variables(e))
            ok = True
            for un, uk in set(ways[v]):
                path = [(n, k + 1, len(self.blocks[n][0]) if un != n else uk)]
                if un != n or uk <= k:
                    m, seen = un, {un}
                    path = [(un, 0, uk)]
                    while True:
                        ps = preds[m]
                        if len(ps) != 1 or m == self.entry or ps[0] in seen and ps[0] != n:
                            ok = False
                            break
                        m = ps[0]
                        if m == n:
                            path.append((n, k + 1, len(self.blocks[n][0])))
                            break
                        seen.add(m)
                        path.append((m, 0, len(self.blocks[m][0])))
                if not ok:
                    break
                for m, i, j in path:
                    if any(self.blocks_move(es, rs, s) for s in self.blocks[m][0][i:j]):
                        ok = False
                        break
                if not ok:
                    break
                if any(r[0] == "io" for r in rs):
                    s = (self.blocks[un][0] + [self.blocks[un][1]])[uk]
                    if any(r[0] in ("io", "call") for x in ([s[2]] if s[0] in ("set", "put") else []) for r in reads(x)) or un != n:
                        ok = False
                        break
            if not ok:
                continue
            for un, uk in set(ways[v]):
                st, t = self.blocks[un]
                put = lambda x: swap(x, v, e)
                if uk == len(st):
                    self.blocks[un][1] = self.change(t, put)
                else:
                    st[uk] = self.change(st[uk], put)
            self.blocks[n][0][k] = ("set", v, ZERO)       # dropped as dead
            changed = True
            break_now = True
            return True
        return changed

    def narrow(self):
        """sums that never leave a byte after all"""
        some = False
        sets = defaultdict(list)
        for st, t in self.blocks.values():
            for q in st:
                for v in self.sets(q):
                    sets[v].append(q)
        for v in [v for v in self.wide if v in WIDE and v in sets]:
            if all(q[0] == "set" and span(q[2])[0] >= 0 and span(q[2])[1] <= 255 for q in sets[v]):
                del WIDE[v], self.wide[v]
                some = True
        if some:
            for n, (st, t) in self.blocks.items():
                self.blocks[n] = [[self.change(s, tidy) for s in st], self.change(t, tidy)]
        return some

    def optimize(self):
        for n in self.blocks:
            st, t = self.blocks[n]
            self.blocks[n] = [[self.change(s, tidy) for s in st], self.change(t, tidy)]
        self.reachable()
        self.drop_dead()
        self.webs()
        for _ in range(2000):
            if not self.inline() and not self.narrow():
                break
            self.drop_dead()
        self.reachable()
        self.join_conditions()

    def join_conditions(self):
        """if (a) goto L; if (b) goto L; -> if (a || b) goto L; and blocks that only lead on"""
        again = True
        while again:
            again = False
            preds = self.preds()
            for n, (st, t) in list(self.blocks.items()):
                if n not in self.blocks:
                    continue
                if t[0] == "goto" and len(preds[t[1]]) == 1 and t[1] != self.entry and t[1] != n:
                    s2, t2 = self.blocks.pop(t[1])
                    self.blocks[n] = [st + s2, t2]
                    again = True
                    break
                if not st and t[0] == "goto" and t[1] != n and n != self.entry:
                    for p in preds[n]:
                        q = self.blocks[p][1]
                        for i in range(1 if q[0] == "goto" else 2, len(q)):
                            if q[i] == n:
                                q[i] = t[1]
                        if q[0] == "if" and q[2] == q[3]:
                            q[:] = ["goto", q[2]]
                    del self.blocks[n]
                    again = True
                    break
                if t[0] != "if":
                    continue
                for side in (2, 3):
                    m = t[side]
                    if m == n or len(preds[m]) != 1 or self.blocks[m][0] or self.blocks[m][1][0] != "if":
                        continue
                    u = self.blocks[m][1]
                    other = t[5 - side]
                    if any(r[0] == "io" for r in reads(u[1])):
                        continue
                    if other not in u[2:]:
                        continue
                    c1 = t[1] if side == 3 else simple(("not", t[1]))       # taken: straight to `other`
                    c2 = u[1] if u[2] == other else simple(("not", u[1]))
                    rest = u[3] if u[2] == other else u[2]
                    if rest == other:
                        continue
                    self.blocks[n][1] = ["if", simple(("or", c1, c2)), other, rest]
                    del self.blocks[m]
                    again = True
                    break
                if again:
                    break


# ---- blocks to if and while --------------------------------------------------------------------------------
# ("s", statement)  ("if", cond, then, else)  ("loop", body)  ("while", c, body)  ("do", body, c)
# ("break",) ("continue",) ("goto", n) ("label", n) ("ret", values)

class Shape:
    def __init__(self, lift):
        self.b = lift.blocks
        self.entry = lift.entry
        self.order()
        self.labels = set()
        self.done = set()
        self.tree = self.run(self.entry, None, None)
        self.tree = self.neat(self.tree)

    def order(self):
        succ = Lift.succ
        post, seen = [], set()
        stack = [(self.entry, iter(succ(self.b[self.entry][1])[::-1]))]
        seen.add(self.entry)
        while stack:
            n, it = stack[-1]
            for s in it:
                if s not in seen:
                    seen.add(s)
                    stack.append((s, iter(succ(self.b[s][1])[::-1])))
                    break
            else:
                post.append(n)
                stack.pop()
        self.rpo = {n: k for k, n in enumerate(reversed(post))}
        self.pred = defaultdict(list)
        for n in self.rpo:
            for s in succ(self.b[n][1]):
                self.pred[s].append(n)
        idom = {self.entry: self.entry}
        changed = True
        while changed:
            changed = False
            for n in sorted(self.rpo, key=self.rpo.get):
                if n == self.entry:
                    continue
                new = None
                for p in self.pred[n]:
                    if p in idom:
                        if new is None:
                            new = p
                        else:
                            a, b = p, new
                            while a != b:
                                while self.rpo[a] > self.rpo[b]:
                                    a = idom[a]
                                while self.rpo[b] > self.rpo[a]:
                                    b = idom[b]
                            new = a
                if idom.get(n) != new:
                    idom[n] = new
                    changed = True
        self.idom = idom
        self.children = defaultdict(list)
        for n, d in idom.items():
            if n != d:
                self.children[d].append(n)
        self.loops = {}
        for n in self.rpo:
            for s in succ(self.b[n][1]):
                if self.dominates(s, n):
                    body = self.loops.setdefault(s, {s})
                    todo = [n]
                    while todo:
                        q = todo.pop()
                        if q not in body:
                            body.add(q)
                            todo += self.pred[q]

    def dominates(self, a, b):
        while self.rpo[b] > self.rpo[a]:
            b = self.idom[b]
        return a == b

    def short_end(self, n):
        st, t = self.b[n]
        return t[0] == "ret" and not st

    def jump(self, n, follow, loop):
        if n == follow:
            return []
        if loop and n == loop[0]:
            return [("continue",)]
        if loop and n == loop[1]:
            return [("break",)]
        if self.short_end(n):
            return [("ret", self.b[n][1][1])]
        if n not in self.done and n not in self.later:
            return self.run(n, follow, loop)
        self.labels.add(n)
        return [("goto", n)]

    later = frozenset()

    def run(self, n, follow, loop):
        """block n and all it dominates"""
        kids_ = sorted((c for c in self.children[n] if not self.short_end(c)), key=self.rpo.get)
        if n in self.loops:
            body = self.loops[n]
            outside = [c for c in self.under(n) if c not in body and self.idom[c] in body and not self.short_end(c)]
            merges = [c for c in outside if len(self.pred[c]) > 1]
            after = merges if merges else outside
            after = sorted(after, key=self.rpo.get)
            if not merges and len(outside) > 1:
                after = [max(outside, key=self.rpo.get)]
            self.later = self.later | set(after)
            first = after[0] if after else follow
            inner = self.straight(n, [c for c in kids_ if c not in after], n, (n, first))
            out = [("label", n), ("loop", inner)]
            return out + self.chain(after, follow, loop)
        return [("label", n)] + self.straight(n, kids_, follow, loop)

    def under(self, n):
        out, todo = [], [n]
        while todo:
            q = todo.pop()
            for c in self.children[q]:
                out.append(c)
                todo.append(c)
        return out

    def chain(self, nodes, follow, loop):
        out = []
        for k, c in enumerate(nodes):
            nxt = nodes[k + 1] if k + 1 < len(nodes) else follow
            self.later = self.later - {c}
            if c not in self.done:
                out += self.run(c, nxt, loop)
        return out

    def straight(self, n, children, follow, loop):
        """n's own statements and end, then the blocks where its ways meet again"""
        self.done.add(n)
        merges = [c for c in children if len([p for p in self.pred[c] if not self.dominates(c, p)]) > 1 and c not in self.later]
        self.later = self.later | set(merges)
        st, t = self.b[n]
        out = [("s", s) for s in st]
        nxt = merges[0] if merges else follow
        if t[0] == "ret":
            out.append(("ret", t[1]))
        elif t[0] == "goto":
            out += self.jump(t[1], nxt, loop)
        else:
            yes, no = self.jump(t[2], nxt, loop), self.jump(t[3], nxt, loop)
            out += self.branch(t[1], yes, no)
        return out + self.chain(merges, follow, loop)

    @staticmethod
    def leaves(part):
        if not part:
            return False
        q = part[-1]
        if q[0] in ("ret", "goto", "break", "continue"):
            return True
        if q[0] == "if":
            return Shape.leaves(q[2]) and Shape.leaves(q[3])
        return q[0] == "loop" and not Shape.has_break(q[1])

    @staticmethod
    def has_break(part):
        for q in part:
            if q[0] == "break" or q[0] == "if" and (Shape.has_break(q[2]) or Shape.has_break(q[3])):
                return True
        return False

    def branch(self, c, yes, no):
        bare = lambda p: [q for q in p if q[0] != "label"]
        size = lambda p: sum(1 + (size(q[2]) + size(q[3]) if q[0] == "if" else size(q[1]) if q[0] == "loop" else 0) for q in p)
        if not bare(yes):
            return yes + [("if", simple(("not", c)), no, [])] if bare(no) else yes + no
        if not bare(no):
            return [("if", c, yes, [])] + no
        if self.leaves(yes) and self.leaves(no):
            if size(no) < size(yes):
                return [("if", simple(("not", c)), no, [])] + yes
            return [("if", c, yes, [])] + no
        if self.leaves(yes):
            return [("if", c, yes, [])] + no
        if self.leaves(no):
            return [("if", simple(("not", c)), no, [])] + yes
        return [("if", c, yes, no)]

    def neat(self, part):
        out = []
        for q in part:
            if q[0] == "label" and q[1] not in self.labels:
                continue
            if q[0] == "if":
                q = ("if", q[1], self.neat(q[2]), self.neat(q[3]))
            elif q[0] == "loop":
                q = self.loop(self.neat(q[1]))
            out.append(q)
        return out

    def loop(self, body):
        """for (;;) with its condition at an end becomes while or do"""
        def has_continue(p):
            return any(q[0] == "continue" or q[0] == "if" and (has_continue(q[2]) or has_continue(q[3])) for q in p)
        if body and body[-1] == ("continue",):
            body = body[:-1]
        if body and body[0][0] == "if" and body[0][2] == [("break",)] and not body[0][3]:
            return ("while", simple(("not", body[0][1])), body[1:])
        if body and body[-1] == ("break",) and len(body) > 1 and body[-2][0] == "if" and body[-2][2] == [("continue",)] and not body[-2][3] and \
                not has_continue(body[:-2]):
            return ("do", body[:-2], body[-2][1])
        if body and body[-1][0] == "if" and body[-1][2] == [("break",)] and not body[-1][3] and not has_continue(body[:-1]):
            return ("do", body[:-1], simple(("not", body[-1][1])))
        return ("loop", body)


# ---- printing --------------------------------------------------------------------------------------------

PREC = {"or": 1, "and": 2, "|": 3, "^": 4, "&": 5, "==": 6, "!=": 6, "<": 7, ">=": 7, ">": 7, "<=": 7, "<<": 8, ">>": 8, "+": 9, "-": 9}
CARD = {3: "cd_read", 6: "cd_play", 7: "cd_search", 8: "cd_pause", 9: "cd_fade"}


def number(n):
    return str(n) if n < 10 else f"0x{n:02X}"


DEFINED = re.compile(r"^(?:static )?[a-zA-Z]\w*(?: \*?|\* )(\w+)\([^;{}]*\)\s*\{", re.M)


class Names:
    """the functions' names, from decomp/config/functions.tsv (id, name). While they are being given, the code's symbols
    stay f_<id> and names.h turns each name into that; with REAL_NAMES set, they are the names."""

    def __init__(self, real=False):
        cfg = Path(__file__).resolve().parents[1] / "config"
        rows = lambda n: [r.split("\t") for r in patiently((cfg / n).read_text).split("\n") if r and r[0] != "#"] if (cfg / n).exists() else []
        self.fn = {r[0]: r[1] for r in rows("functions.tsv")}
        self.before = {r[0]: r[2].split() for r in rows("functions.tsv") if len(r) > 2}      # names it had: still good
        self.id = {n: i for i, ns in self.before.items() for n in ns} | {n: i for i, n in self.fn.items()}
        self.real = real or bool(os.environ.get("REAL_NAMES"))
        self.used = set()
        # functions written by hand in decomp/src take the place of lifted ones; and what they use of the RAM
        text = "".join(p.read_text(encoding="utf-8") for p in sorted((cfg.parent / "src").rglob("*.c")))
        self.by_hand = {self.symbol(n) for n in DEFINED.findall(text)}
        self.by_hand_used = {(k, int(a, 16)) for k, a in re.findall(r"\b([AB])_([0-9A-F]{4})\b", text)}
        self.by_hand_forms = set(re.findall(r"\bcall_at_(\w+)\(", text))

    def symbol(self, name):
        """a name in the source -> the symbol it is"""
        i = self.id.get(name, name[2:] if name.startswith("f_") else None)
        return name if i is None else self.fn.get(i, "f_" + i) if self.real else "f_" + i

    def function(self, f):
        return self.fn.get(f.id, "f_" + f.id) if self.real else "f_" + f.id

    def shown(self, symbol):
        return self.fn.get(symbol[2:], symbol)

    def byte(self, a):
        self.used.add(("B", a))
        return f"B_{a:04X}"

    def arr(self, a):
        self.used.add(("A", a))
        return f"A_{a:04X}"

    def write_header(self, path):
        text = "/* The functions' names while they are being given (functions.tsv). Written by the tools. */\n#pragma once\n"
        text += "".join(f"#define {n} f_{i}\n" for n, i in sorted(self.id.items(), key=lambda q: (q[1], q[0]))) if not self.real else ""
        if not path.exists() or patiently(path.read_text) != text:
            put(path, text)


def signature(uses, out, hands=(), twice=False):
    """(return register or None, registers given through pointers, argument registers)"""
    order = [r for r in "caxyznv" if r in out]
    ret = "leave" if twice else next((r for r in order if r not in hands), None)
    return ret, [r for r in order if r != ret], [r for r in REGS if r in uses]


class Printer:
    def __init__(self, names):
        self.n = names

    def e(self, e, prec=0):
        t = e[0]
        if t == "k":
            return number(e[1]) if e[1] >= 0 else str(e[1])
        if t == "v":
            return e[1]
        if t == "p":
            return self.table(e) if not e[2] or prec <= PREC["+"] else f"({self.table(e)})"
        if t == "m":
            return self.n.byte(e[1])
        if t == "ix":
            return f"{self.n.arr(e[1])}[{self.e(e[2])}]"
        if t == "zx":
            return f"zp[(u8)({number(e[1])} + {self.e(e[2], 9)})]"
        if t == "rd":
            return f"rd({self.address(e[1])})"
        if t == "io":
            return f"io_rd({self.address(e[1])})"
        if t == "ptr":
            return f"PTR({self.n.byte(e[1])})"
        if t == "mpr":
            return f"bank_at({e[1]})"
        if t == "u8":
            return f"(u8)({self.e(e[1])})" if e[1][0] in BINARY else f"(u8){self.e(e[1], 20)}"
        if t == "neg":
            q = e[1][1] if e[1][0] == "u8" else e[1]
            s = f"(s8)({self.e(q)}) < 0" if q[0] in BINARY else f"(s8){self.e(q, 20)} < 0"
            return f"({s})" if prec > 7 else s
        if t == "not":
            q = e[1]
            if q[0] == "neg":
                s = self.e(q, 0)[:-3] + ">= 0"
                return f"({s})" if prec > 7 else s
            return "!" + self.e(q, 20)
        if t == "fn":
            return f"{e[1]}({', '.join(self.e(q) for q in e[2])})"
        if t == "lost":
            return f"LEFTOVER({e[1]})"
        if t == "old":
            return f"r_{e[1]} ? *r_{e[1]} : LEFTOVER({e[1]})"
        p = PREC[t]
        op = {"and": "&&", "or": "||"}.get(t, t)
        s = f"{self.e(e[1], p)} {op} {self.e(e[2], p + 1)}"
        clear = prec > p or prec and p in (3, 4, 5, 8) and prec != p or prec == 1 and p == 2
        return f"({s})" if clear else s

    @staticmethod
    def table(e):
        return f"table{e[1] + 1}" + (f" + {number(e[2])}" if e[2] else "")

    def address(self, e):
        if e[0] == "k":
            return f"0x{e[1]:04X}"
        if e[0] == "+" and e[2][0] in ("k", "p"):
            base = f"0x{e[2][1]:04X}" if e[2][0] == "k" else self.e(e[2])
            return f"{base} + {self.e(e[1], 10)}"
        return self.e(e)

    def value(self, e):
        """a value stored in a byte: the cut to 8 bits is the store's"""
        return self.e(e[1] if e[0] == "u8" else e)

    def call(self, q):
        _, res, how, args, inout = q
        got = dict(res)
        if how[0] == "card":
            name = f"card_{how[1]}"
            regs = [r for r in REGS if r in bios_effect(0xE000 + 3 * how[1])[1]]
            ret, ptrs, _ = signature((), regs)
            extra = []
        elif how[0] == "helper":
            ret, ptrs, name, extra = "a", (), how[1], []
        elif how[0] == "function":
            ret, ptrs, _ = signature(how[1].uses, how[1].out, how[1].hands, how[1].twice)
            name = self.n.function(how[1])
            extra = [self.table(k) if k[0] == "p" else f"0x{k[1]:04X}" for k in how[2]]
        else:
            u, g = how[2], how[3]
            args_ = {r: V(v) for r, v in res if v and r in inout}
            args_ |= {r: a for r, a in zip([r for r in REGS if r in u], args)}
            if not g and "leave" not in got:
                form = "".join(r for r in REGS if r in u)
                s = f"call_at{'_' + form if form else ''}({', '.join([self.address(how[1])] + [self.value(a) for a in args])})"
                return s, None
            regs = ", ".join(f".{r} = {self.value(a)}" for r, a in args_.items())
            lines = [f"regs = call_regs({self.address(how[1])}, (Regs){{{regs or '0'}}})"]
            lines += [f"{v} = regs.{r}" for r, v in res if v is not None]
            return lines, "regs"
        a = [self.value(x) for x in args] + extra
        for r in ptrs:
            v = got.get(r)
            a.append(f"&{v}" if v else "NULL")
        return f"{name}({', '.join(a)})", got.get(ret) if ret else None

    def statement(self, q):
        k = q[0]
        if k == "set":
            v, e = q[1], q[2]
            return [self.assign(v, V(v), e) + ";"]
        if k == "put":
            L, e = q[1], q[2]
            if L[0] == "rd":
                return [f"wr({self.address(L[1])}, {self.value(e)});"]
            if L[0] == "io":
                return [f"io_wr({self.address(L[1])}, {self.value(e)});"]
            if L[0] == "mpr":
                return [f"set_bank({L[1]}, {self.value(e)});"]
            return [self.assign(self.e(L), L, e) + ";"]
        if k == "do":
            return [f"{q[1]}({', '.join(self.address(a) if a[0] == 'k' and a[1] > 255 or q[1] in ('io_read',) else self.e(a) for a in q[2])});"]
        s, v = self.call(q)
        if isinstance(s, list):
            return [x + ";" for x in s]
        return [f"{v} = {s};" if v else s + ";"]

    def assign(self, text, L, e):
        w = e[1] if e[0] == "u8" and L[1] not in WIDE else e
        if w[0] in ("+", "-", "&", "|", "^", "<<", ">>") and w[1] == L:
            if w[0] in "+-" and w[2] == ONE:
                return text + w[0] * 2
            return f"{text} {w[0]}= {self.e(w[2])}"
        return f"{text} = {self.e(w)}"

    def tree(self, part, f, tab=1):
        out = []
        pad = "    " * tab
        for q in part:
            k = q[0]
            if k == "s":
                out += [pad + s for s in self.statement(q[1])]
            elif k == "ret":
                ret, ptrs, _ = signature(f.uses, f.out, f.hands, f.twice)
                vals = {r: e for r, e in zip([r for r in REGS if r in f.out] + ["leave"], q[1])}
                for r in ptrs:
                    if vals[r] == ("same",):
                        continue
                    out.append(f"{pad}if (r_{r}) *r_{r} = {self.value(vals[r])};")
                out.append(f"{pad}return {self.value(vals[ret])};" if ret else pad + "return;")
            elif k == "if":
                out.append(f"{pad}if ({self.e(q[1])}) {{")
                out += self.tree(q[2], f, tab + 1)
                while q[3]:
                    if len(q[3]) == 1 and q[3][0][0] == "if":
                        q = q[3][0]
                        out.append(f"{pad}}} else if ({self.e(q[1])}) {{")
                        out += self.tree(q[2], f, tab + 1)
                    else:
                        out.append(pad + "} else {")
                        out += self.tree(q[3], f, tab + 1)
                        break
                out.append(pad + "}")
            elif k == "loop":
                out += [pad + "for (;;) {", *(self.tree(q[1], f, tab + 1) or [pad + "    idle();"]), pad + "}"]
            elif k == "while":
                out += [f"{pad}while ({self.e(q[1])}) {{", *(self.tree(q[2], f, tab + 1) or [pad + "    idle();"]), pad + "}"]
            elif k == "do":
                out += [pad + "do {", *self.tree(q[1], f, tab + 1), f"{pad}}} while ({self.e(q[2])});"]
            elif k == "goto":
                out.append(f"{pad}goto {self.label(q[1])};")
            elif k == "label":
                out.append(f"{self.label(q[1])}:;")
            else:
                out.append(f"{pad}{k};")
        return out

    @staticmethod
    def label(n):
        return "L_" + "_".join(f"{q:04X}" if isinstance(q, int) else q for q in ((n,) if isinstance(n, (int, str)) else n[1:]))

    def head(self, f):
        ret, ptrs, args = signature(f.uses, f.out, f.hands, f.twice)
        kind = lambda r: "u8" if r in "axy" else "bool"
        a = [f"{kind(r)} {r}" for r in args] + [f"u16 table{k + 1}" for k in range(len(f.params))] + [f"{kind(r)} *r_{r}" for r in ptrs]
        return f"{kind(ret) if ret else 'void'} {self.n.function(f)}({', '.join(a) or 'void'})"

    def function(self, f, lift, shape):
        body = self.tree(shape.tree, f)
        while body and body[-1] == "    return;":
            body.pop()
        params = set(lift.params)
        names = []
        for n, (st, t) in lift.blocks.items():
            for q in st:
                names += [v for v in Lift.sets(q) if v and v not in params]
        by = defaultdict(list)
        for v in dict.fromkeys(names):
            by["int" if v in lift.wide else "bool" if v[0] in "cznvl" or v[0] == "s" and v[-1] in "cznv" else "u8"].append(v)
        decl = [f"    {k} {', '.join(v)};" for k, v in by.items()]
        if any("regs = " in s for s in body):
            decl.append("    Regs regs;")
        if any(s.strip() and s.endswith(":;") for s in body[-1:]):
            body.append("    return;")
        return "\n".join([self.head(f), "{", *decl, *([""] if decl else []), *body, "}"])


def lift(f, names):
    WIDE.clear()
    l = Lift(f)
    return Printer(names).function(f, l, Shape(l))


def fnv(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = (h ^ b) * 0x100000001B3 & 0xFFFFFFFFFFFFFFFF
    return h


POSITION = re.compile(r"A_(2B70|2BC8)\[(\w+)\]|B_(2[BC][0-9A-F]{2})\b")


def seen(c, which):
    """the function's text with the reads of objects' places (`which`: their numbers, or all) as the wide
    picture shows them"""
    n = 0
    done = set()

    def one(m):
        nonlocal n
        line, after = c[c.rfind("\n", 0, m.start()) + 1:m.start()], c[m.end():m.end() + 4]
        if m[3] and not 0x2B70 <= int(m[3], 16) < 0x2C20:
            return m[0]
        if not line.strip() and re.match(r" = ", after):
            return m[0]
        n += 1
        if m[3] or not (n in which if which else not re.match(r"\+\+|--| [-+|&^]?= ", after)):
            return m[0]
        done.add(n)
        return f"{'SEEN_PAGE' if m[1] == '2B70' else 'SEEN_LOW'}({m[2]})"

    new = POSITION.sub(one, c)
    return new if done and (not which or done == set(which)) else None


def edge(c):
    """the function's text with every object it puts at a fixed place going on past the picture's edge"""
    out, after = c.split("\n"), {}
    for k, l in enumerate(out):
        m = re.match(r"( *)A_2B70\[(\w+)\] = (0x01|1|0xFF|rd\(.*\));", l)
        if m:
            low = [j for j in range(max(k - 4, 0), min(k + 5, len(out))) if out[j].startswith(f"{m[1]}A_2BC8[{m[2]}] = ")]
            if low:
                after[max(k, min(low, key=lambda j: abs(j - k)))] = f"{m[1]}from_the_edge({m[2]});"
    return "\n".join(l + ("\n" + after[k] if k in after else "") for k, l in enumerate(out)) if after else None


def for_wide(f, c, found):
    """as config/wide.tsv has it (of functions at the same address in different areas, those it fits)"""
    for row in WIDE_PLACES:
        i, what, which = row
        if f.id.startswith(i):
            new = edge(c) if what == "edge" else seen(c, () if which == "all" else tuple(map(int, which.split())))
            if new:
                c = new
                found.add(tuple(row))
    return c


WIDE_PLACES = [r.split("\t") for r in (Path(__file__).resolve().parents[1] / "config/wide.tsv").read_text().split("\n") if r and r[0] != "#"]


TIMES = Path(__file__).resolve().parents[1] / "config/time.tsv"      # by check.py --times
USUAL_TIME = "12, 70"


def call_form(q):
    """the helper that calls the routine at an address with values in the registers `q`"""
    return f"#define call_at_{q}(at, {', '.join('v' + r for r in q)}) ((void)call_regs(at, (Regs){{{', '.join(f'.{r} = v{r}' for r in q)}}}))"


def write(fs, names, out, files=16, port=False):
    """All functions as C files in `out`, with game.h's tables of which is where. For one that isn't lifted,
    a stub that runs the original. port: what the port is built with, all functions being in decomp/src, by their
    names (decomp/port: functions.h and bindings.c; no code of the game, only where on the disc each function is)."""
    out.mkdir(parents=True, exist_ok=True)
    used = set()
    got = everything(fs, used)
    names.used = used
    pr = Printer(names)
    form = lambda f: signature(f.uses, f.out, f.hands, f.twice)
    bits = lambda rs: sum(1 << n for n, r in enumerate(REGS) if r in rs)
    typ = lambda r: "u8" if r in "axy" else "bool"

    def through_regs(f, call):
        """the function's body written with a Regs: `call` turns `r` into what it leaves"""
        ret, ptrs, args = form(f)
        out = [f"    Regs r = {{{', '.join([f'.{r} = {r}' for r in args] + [f'.{r} = r_{r} ? *r_{r} : LEFTOVER({r})' for r in ptrs if r in f.hands]) or '0'}}};",
               f"    r = {call};"]
        out += [f"    if (r_{q}) *r_{q} = r.{q};" for q in ptrs]
        return out + ([f"    return r.{ret};"] if ret else [])

    def here_now(f):
        """which of its places is mapped now"""
        s = f"0x{f.places[-1][0]:04X}"
        for p in f.places[-2::-1]:
            s = f"is_place(0x{p[0]:04X}, 0x{fnv(b''.join(b for a, b in f.raw[p]['ins'] if a >> 13 == p[0] >> 13)):016X}ull) ? 0x{p[0]:04X} : {s}"
        return s

    used |= names.by_hand_used
    text, glue, forms, found = [], [], set(names.by_hand_forms), set()
    for n, c, why in got:
        f = fs[n]
        if names.function(f) in names.by_hand:
            continue
        if c is None:
            c = "\n".join([pr.head(f), "{", f"    /* not lifted: {why} */", f"    u16 place = {here_now(f)};", *through_regs(f, "run_original(place, r)"), "}"])
        else:
            c = for_wide(f, c, found)
        forms |= set(re.findall(r"\bcall_at_(\w+)\(", c))
        text.append(c)
    by_hand = {f.id[:7] for f in fs if names.function(f) in names.by_hand}
    if not port:
        names.write_header(out / "names.h")
        put(out / "functions.h", '#include "lifted.h"\n#include "names.h"\n')
    if lost := [r for r in WIDE_PLACES if tuple(r) not in found and r[0] not in by_hand]:
        raise SystemExit(f"wide.tsv: not in the code: {lost}")
    heads = [f"/* {'All functions, by address. Written by tools/lift.py --port' if port else 'written by lift.py --write'} */", '#pragma once', '#include "game.h"', ""]
    heads += [f"#define {k}_{a:04X} {f'(*at_ram(0x{a & 0x1FFF:04X}))' if k == 'B' else f'at_ram(0x{a & 0x1FFF:04X})'}" for k, a in sorted(used) if not port]
    heads.append("#define call_at(at) ((void)call_regs(at, (Regs){0}))")
    heads += [call_form(q) for q in sorted(forms)]
    for n, (u, d) in BIOS.items():
        ret, ptrs, args = signature(u, d)
        a = ", ".join([f"{typ(r)} {r}" for r in args] + [f"{typ(r)} *r_{r}" for r in ptrs]) or "void"
        body = f"Regs r = card({n}, (Regs){{{', '.join(f'.{r} = {r}' for r in args) or '0'}}}); " + "".join(f"if (r_{r}) *r_{r} = r.{r}; " for r in ptrs)
        heads.append(f"static inline {typ(ret) if ret else 'void'} card_{n}({a}) {{ {body}{f'return r.{ret};' if ret else '(void)r;'} }}")
    heads += ["", *(pr.head(f) + ";" for f in fs), ""]
    save = lambda n, t: (out / n).write_text(t, newline="\n") if not (out / n).exists() or (out / n).read_text() != t else None
    save("functions.h" if port else "lifted.h", "\n".join(heads))
    if port and text:
        print(len(text), "functions aren't in decomp/src yet: part*.c")
    size = len(text) // files + 1
    for k in range(files):
        if port and not text:
            break
        save(f"part{k:02d}.c", '#include "view.h"\n#include "lifted.h"\n\n' + "\n\n".join(text[k * size:(k + 1) * size]) + "\n")
    spans, places, rows = [], [], []
    lifted = {n for n, c, why in got if c is not None}
    # which may wait for the next screen: idle() in it, or in what it calls or goes on to
    waits = {fs[n] for n, c, why in got if c and "idle();" in c}
    more = True
    while more:
        new = {f for f in fs if f not in waits and any(g in waits for ts in [*f.calls.values(), *f.targets.values()] for g in ts)}
        waits |= new
        more = bool(new)
    order = {f: n for n, f in enumerate(fs)}
    calls = []
    times = {r[0]: f"{r[1]}, {r[2]}" for r in (q.split("\t") for q in TIMES.read_text().split("\n") if q and q[0] != "#")} if TIMES.exists() else {}
    for n, f in enumerate(fs):
        ret, ptrs, args = form(f)
        first = len(calls)
        calls += sorted({order[g] for ts in [*f.calls.values(), *f.targets.values()] for g in ts if g in order})
        rows.append(f'    {{"{names.function(f)}", {bits(f.uses)}, {bits(set(f.out) | {r for r, v in f.known.items() if r in f.maydef and v[0] in "kmin"})}, {bits(f.kept)}, {int(f.interrupts) | (n in lifted) * 2 | (f in waits) * 4}, {f.pulls}, (void *){names.function(f)}, {first}, {times.get(f.id, USUAL_TIME)}, 0x{f.clobbers & ~f.gives:X}}},')
        for j, p in enumerate(f.places):
            code = [(pc, b) for pc, b in f.raw[p]["ins"] if pc >> 13 == p[0] >> 13]
            sp = []
            for pc, b in code:
                if sp and sp[-1][0] + sp[-1][1] == pc - p[0]:
                    sp[-1][1] += len(b)
                else:
                    sp.append([pc - p[0], len(b)])
            lost = [f" LOST({r});" for r in REGS if r in f.maydef and r not in f.out and f.known.get(r, ("lost",))[0] == "lost"]
            a = [f"r->{r}" for r in args] + [f"0x{v[j]:04X}" for v in f.params] + [f"&r->{r}" for r in ptrs]
            # what C callers know without being given it, the original's want in its register
            told = {r: v for r, v in f.known.items() if r in f.maydef and r not in f.out and v[0] in "kmin"}
            lost += [f" r->{r} = {f'0x{v[1]:02X}' if v[0] == 'k' else f'rd(0x{v[1]:04X})' if v[0] == 'm' else 'in.' + v[1]};" for r, v in told.items()]
            was = "Regs in = *r; " if any(v[0] == "in" for v in told.values()) else ""
            glue.append(f"static void g_{n}_{j}(Regs *r) {{ {was}{f'r->{ret} = ' if ret else ''}{names.function(f)}({', '.join(a)});{''.join(lost)} }}")
            places.append((p[0], len(spans), len(sp), n, fnv(b"".join(b for _, b in code)), f"g_{n}_{j}", min(f.raw[p]["banks"])))
            spans += sp
    places.sort()
    twice = Counter((p[0], p[4]) for p in places)
    twice = [k for k, v in twice.items() if v > 1]
    top = ['#include "lifted.h"', "", "#ifdef CHECK", "#define LOST(q) r->q = LEFTOVER(q)", "#else", "#define LOST(q) (void)0      /* nobody is known to want it: as it was */", "#endif", "", *glue]
    if port:
        top = ["/* Where the original's functions are and what runs for them (game.h: Place, Function, Span). Written by tools/lift.py --port:",
               " * their addresses, the lengths of their code and a sum of it, by which the port knows it when it is loaded. */", '#include "functions.h"', "",
               *(re.sub(r" LOST\(\w\);", "", g).replace("(Regs *r) { ", "(Regs *r) { (void)r; ") for g in glue)]
    save("bindings.c" if port else "glue.c", "\n".join([*top, "", "const Span spans[] = {", *(f"    {{0x{o & 0xFFFF:04X}, {l}}}," for o, l in spans), "};", "",
                              "const Place places[] = {", *(f"    {{0x{pc:04X}, {s}, {m}, {n}, 0x{b:02X}, 0x{h:016X}ull, {g}}}," for pc, s, m, n, h, g, b in places), "};",
                              f"const int n_places = {len(places)}, n_functions = {len(fs)};", "const Function functions[] = {", *rows, f'    {{"", 0, 0, 0, 0, 0, 0, {len(calls)}, 0, 0, 0}}', "};",
                              "const u16 calls[] = {", *("    " + ", ".join(map(str, calls[k:k + 20])) + "," for k in range(0, len(calls), 20)), "};", ""]))
    print(len(lifted), "of", len(fs), "functions written to", out, "; same code in two functions:", len(twice), [hex(k[0]) for k in twice[:8]])


def main():
    fs = scratch.solve(program())
    names = Names()
    if "--port" in sys.argv:
        out = ROOT / "decomp/port" if len(sys.argv) < 3 else Path(sys.argv[2])
        return write(fs, Names(True), out, port=True)
    if "--write" in sys.argv:
        return write(fs, names, WORK / "gen" / "lifted")
    want = [a for a in sys.argv[1:] if a[0] != "-"]
    if want:
        for f in fs:
            if any(f.id.startswith(w) or names.function(f) == w for w in want):
                try:
                    print(lift(f, names), "\n")
                except Unsupported as e:
                    print(f"/* {f.id}: {e} */\n")
        return
    bad = Counter()
    good = lines = gotos = 0
    for n, s, why in everything(fs):
        if s is None:
            bad[re.sub(r"[0-9A-F]{4}", "....", re.sub(r"^\w+ is used", "... is used", why))] += 1
            continue
        good += 1
        lines += s.count("\n") + 1
        gotos += len(re.findall(r"\bgoto\b", s))
    print(good, "functions,", lines, "lines,", gotos, "gotos; not lifted:", sum(bad.values()), bad.most_common(20))


def some(which):
    fs, names, out = scratch.solve(program()), Names(), []
    for n in range(which[0], len(fs), which[1]):
        try:
            out.append((n, lift(fs[n], names), None))
        except Unsupported as e:
            out.append((n, None, str(e)))
    return out, names.used


def everything(fs, used=None):
    """[(number, C or None, why not)] of every function, worked out by several processes"""
    jobs = int(os.environ.get("JOBS", 10))
    with multiprocessing.Pool(jobs) as pool:
        got = pool.map(some, [(k, jobs) for k in range(jobs)], 1)
    if used is not None:
        for _, u in got:
            used |= u
    return sorted(q for part, _ in got for q in part)


if __name__ == "__main__":
    main()
