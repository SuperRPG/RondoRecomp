#!/usr/bin/env python3
"""Finds the game's functions, from what trace.c recorded and a static walk.

Each part of the trace gives contexts: whole machine states, one for each stage area and game mode
it went through, so banks, mappings and jump tables can be followed as the game had them. The walk
starts from every routine that ran and goes on through calls and tables. Code is then cut into
functions: a routine is what is reached from its entry by branches, jumps and falling through; a
stretch reached from more than one entry is a function of its own (a shared tail).

A function is known by its address and its bytes: the same routine in several banks' images or
stages is one function; different code at one address (overlays) is several.

Writes work/decomp/map.pickle (for the other tools; derived from the disc, never committed).

  map.py                  all of it, from the recordings
  map.py --add [PART...]  adds to the map, and leaves what it has as it is: the routines of
                          config/more_code.tsv, and whatever ran in the recordings named and is not
                          in the map. (All of it again would cut routines anew that are in C by now.)
"""
import hashlib
import os
import pickle
import sys
import time
from collections import defaultdict
from dataclasses import replace
from multiprocessing import Pool
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent), str(Path(__file__).resolve().parents[2] / "tools")]
from pce.huc6280 import BRANCH, CALL, HALT, INDIRECT, JUMP, MODE_LEN, OPCODES, RET, decode  # noqa: E402
from program import takes_table  # noqa: E402
from tracedata import ROOT, TRACE, WORK, Part, States, offsets, parts  # noqa: E402

OFF = offsets()
PREFIX = 24
JOBS = int(os.environ.get("JOBS", "12"))
CTX = WORK / "ctx"
CONFIG = ROOT / "decomp" / "config"


ENDS = [mn in ("RTS", "RTI", "BRK", "JMP", "JSR", "BSR", "BRA", "TII", "TDD", "TIN", "TIA", "TAI", "CLI", "SEI", "PLP", "CSL", "CSH", "TAM", "SET")
        or md in ("rel", "zpr") for mn, md, _ in OPCODES]


class Context:
    """The banks as they were in one machine state."""

    def __init__(self, part, st, k):
        self.name = part.dir.name
        w = st.part(k, *OFF["wram"])
        self.zp = w[:0x100]
        self.area = (w[0x30], w[0x81], w[0xA2], w[0x9F])
        self.mpr = tuple(st.part(k, *OFF["mpr"]))
        sr, cd = st.part(k, *OFF["superram"]), st.part(k, *OFF["cdram"])
        self.bank = {0x68 + i: sr[i * 0x2000:(i + 1) * 0x2000] for i in range(24)}
        self.bank.update({0x80 + i: cd[i * 0x2000:(i + 1) * 0x2000] for i in range(8)})
        self.bank[0xF8] = w
        self.decoded = {}

    def instr(self, rd, b, pc):
        """decode(), once for each place"""
        if pc & 0x1FFF > 0x1FF8:
            return decode(rd, pc)
        i = self.decoded.get((b, pc), 0)
        if i == 0:
            i = self.decoded[b, pc] = decode(rd, pc)
        return i

    def reader(self, mpr):
        bank = self.bank

        def rd(a):
            b = bank.get(mpr[a >> 13])
            return None if b is None else b[a & 0x1FFF]
        return rd


def pick_states(d, st):
    """one state for each distinct (mode, step, area, character), from late in its stay"""
    seen = {}
    zo = OFF["wram"][0]
    for k in range(st.count):
        z = st.part(k, zo, 0x100)
        seen[(z[0x30], z[0x81], z[0xA2], z[0x9F])] = k
    return sorted(set(seen.values()))


class Walk:
    """Every instruction reached in one context: (bank, pc) -> (Instr, mpr tuples). An instruction that ran
    did so under the mappings that were recorded, wherever the walk comes from; elsewhere they are followed
    through TAM, and a call is taken to leave them alone."""

    def __init__(self, ctx, part, starts, reject=frozenset(), extra=(), known={}):
        self.ctx = ctx
        self.is_code = known              # (bank, pc) of routines, whatever they look like: the mappings they run under
        self.reject = reject
        self.ins = {}
        self.recorded = defaultdict(set)  # (bank, pc) -> the mappings it really ran under
        for pc, b, by, image, called, n, mprs in part.insns:
            for m in mprs:
                self.recorded[(b, pc)].add(part.mprs[m])
        self.part_mprs = part.mprs
        self.inside = defaultdict(set)    # bank -> bytes inside an instruction that ran (not its first)
        self.first = defaultdict(set)     # bank -> first bytes of instructions that ran
        for pc, b, by, image, called, n, mprs in part.insns:
            im = ctx.bank.get(b)
            if im is not None and im[pc & 0x1FFF:(pc & 0x1FFF) + len(by)] == by[:0x2000 - (pc & 0x1FFF)]:
                self.first[b].add(pc)
                self.inside[b].update(range(pc + 1, pc + len(by)))
        for b in self.first:
            self.inside[b] -= self.first[b]
        self.tried = {}
        self.seen = set()
        self.real = {}                    # (bank, pc) of an instruction that ran -> the mappings it ran under
        for pc, b, by, image, called, n, mprs in part.insns:
            im = ctx.bank.get(b)
            if im is not None and im[pc & 0x1FFF:(pc & 0x1FFF) + len(by)] == by[:0x2000 - (pc & 0x1FFF)]:
                self.real.setdefault((b, pc), set()).update(part.mprs[m] for m in mprs)
        self.entries = {}                 # (bank, pc) -> kind
        self.targets = {}                 # indirect jump site -> targets
        self.calls = defaultdict(set)     # (bank, pc) of a call or jump -> (bank, pc) it reaches
        self.bad = []
        self.unknown = set()
        self.work = []
        bank = ctx.bank
        for pc, b, by, image, mprs in starts:
            im = bank.get(b)
            if im is None:
                continue
            o = pc & 0x1FFF
            if im[o:o + PREFIX] != part_image(part, image)[o:o + PREFIX]:
                continue
            for m in mprs:
                self.entry(pc, part.mprs[m], "ran")
        for (b, pc), ms in known.items():
            for m in ms:
                self.entry(pc, m, "table")
        for b, pc in extra:
            m = list(ctx.mpr)
            m[2], m[3], m[7] = 0x69, 0x6A, 0
            if m[pc >> 13] == b:
                self.entry(pc, tuple(m), "ran")
            else:
                for r in part.mprs:
                    if r[pc >> 13] == b and r[2] == 0x69 and r[7] == 0:
                        self.entry(pc, r, "played")
                        break
        self.run()

    def entry(self, pc, mpr, kind):
        mpr = self.settle(pc, mpr)
        b = mpr[pc >> 13]
        if b not in self.ctx.bank or (b, pc) in self.reject or not self.sound(b, pc, mpr):
            return None
        self.entries.setdefault((b, pc), kind)
        self.work.append((pc, mpr, None, (), ()))
        return pc, mpr

    def run(self):
        while self.work:
            self.walk(*self.work.pop())

    def settle(self, pc, mpr):
        """windows whose bank is not known (None) taken from how the code there really ran"""
        if None not in mpr:
            return mpr
        for b in {m[pc >> 13] for m in self.fits(mpr)} if mpr[pc >> 13] is None else {mpr[pc >> 13]}:
            real = [m for m in self.recorded.get((b, pc), ()) if all(x is None or x == y for x, y in zip(mpr, m))]
            if len(real) == 1:
                return real[0]
        return mpr

    def sound(self, b, pc, mpr=None):
        """Does what is at b:pc read as a routine? Every way on, inside its window, ends in a return or a
        jump, without an undefined instruction, BRK, or a clash with code that ran or with itself."""
        win = pc & 0xE000
        after = mpr[(pc >> 13) + 1 & 7] if mpr else None     # code may run on into the next window
        k = (b, pc, after)
        if (b, pc) in self.is_code:
            return True
        if k in self.tried:
            return self.tried[k]
        im, im2 = self.ctx.bank[b], self.ctx.bank.get(after)
        rd = lambda a: im[a & 0x1FFF] if a & 0xE000 == win else im2[a & 0x1FFF] if im2 and a & 0xE000 == win + 0x2000 else None
        ok, todo, starts, mid = True, [pc], set(), set()
        while todo and ok:
            q = todo.pop()
            while q not in starts:
                if q in self.first[b] and q & 0xE000 == win:
                    break                           # joins code that ran
                i = decode(rd, q)
                if i is None or not i.defined or i.mnemonic == "BRK" or q in mid or q in self.inside[b]:
                    ok = False
                    break
                body = set(range(q + 1, q + i.length))
                if body & starts or body & self.first[b]:
                    ok = False
                    break
                starts.add(q)
                mid |= body
                if i.flow in (RET, INDIRECT) or i.flow == CALL and mpr and takes_table(self.ctx.reader(mpr), i.target):
                    break
                if i.flow == BRANCH:
                    todo.append(i.target)
                if i.flow == JUMP:
                    if i.target & 0xE000 != win:
                        ok = 0x4000 <= i.target
                        break
                    q = i.target
                    continue
                if i.flow == CALL and i.target < 0x4000:
                    ok = False
                    break
                q = i.next_addr
        self.tried[k] = ok
        return ok

    def fits(self, mpr):
        return [m for m in self.part_mprs if all(x is None or x == y for x, y in zip(mpr, m))]

    def called(self, b, pc, t, mprs, kind):
        """a call or jump from b:pc to t, under these mappings. One that ran goes where it went, and only
        there; if that isn't loaded in this context, another one has it"""
        real = [m for m in mprs if (m[t >> 13], t) in self.real]
        for m in {m[t >> 13]: m for m in real}.values() if real or kind != "table" and (b, pc) in self.real else mprs:
            k = self.entry(t, m, kind)
            if k:
                self.calls[(b, pc)].add((k[1][t >> 13], t))

    def walk(self, pc, mpr, a, hist, stack):
        rd = self.ctx.reader(mpr)
        zp = self.ctx.zp
        carry = None
        while True:
            m = self.settle(pc, mpr)
            if m != mpr:
                mpr = m
                rd = self.ctx.reader(mpr)
            b = mpr[pc >> 13]
            if b is None:
                self.unknown.add(pc)
                return
            mprs = self.real.get((b, pc))       # it ran: under these
            if ((b, pc) if mprs else (pc, mpr)) in self.seen:
                return
            i = self.ctx.instr(rd, b, pc)
            if i is None or not i.defined or i.mnemonic == "BRK":
                self.bad.append((b, pc))
                return
            self.seen.add((b, pc) if mprs else (pc, mpr))
            after = i.flow == CALL and i.target < 0xE000 and takes_table(rd, i.target)
            if after:
                i = replace(i, flow=INDIRECT)
            self.ins.setdefault((b, pc), (i, set()))[1].update(mprs or (mpr,))
            hist = (hist + (i,))[-14:]
            mn = i.mnemonic
            # the accumulator, for bank switches
            if mn == "LDA":
                o = i.operands[0]
                a = o if i.mode == "imm" else zp[0xDB] if (i.mode == "zp" and o == 0xDB) or (i.mode == "abs" and o == 0x20DB) else None
            elif mn == "CLA":
                a = 0
            elif mn in ("CLC", "SEC"):
                carry = mn == "SEC"
            elif mn == "ADC":
                o = i.operands[0]
                v = o if i.mode == "imm" else zp[0xDB] if i.mode == "zp" and o == 0xDB else None
                a = None if None in (a, v, carry) else (a + v + carry) & 0xFF
                carry = None if a is None else False
            elif mn == "TAM":
                m = list(mpr)
                for k in range(8):
                    if i.operands[0] >> k & 1:
                        m[k] = a
                mpr = tuple(m)
                rd = self.ctx.reader(mpr)
                mprs = None                     # the next one knows better
            elif mn == "TMA":
                v = {mpr[k] for k in range(8) if i.operands[0] >> k & 1}
                a = v.pop() if len(v) == 1 else None
            elif mn == "PLA":
                a, stack = (stack[-1], stack[:-1]) if stack else (None, ())
            elif mn in ("PLX", "PLY", "PLP"):
                stack = stack[:-1]
            elif mn in ("TXA", "TYA", "SAX", "SAY", "AND", "ORA", "EOR", "SBC") or i.mode == "acc":
                a = None
            if mn in ("PHA", "PHX", "PHY", "PHP"):
                stack = (stack + (a if mn == "PHA" else None,))[-12:]
            f = i.flow
            if f == CALL:
                t = i.target
                if t < 0xE000 or mpr[7]:
                    self.called(b, pc, t, mprs or (mpr,), "call")
                a = None
            elif f == BRANCH:
                self.go_on(b, i.target, mprs or (mpr,), a, hist, stack)
            elif f == JUMP:
                if i.target >= 0xE000 and not mpr[7]:
                    self.calls[(b, pc)].add((mpr[i.target >> 13], i.target))
                    return
                if i.target >> 13 != pc >> 13:
                    self.called(b, pc, i.target, mprs or (mpr,), "jump")
                    return
                self.calls[(b, pc)].add((b, i.target))
            elif f == INDIRECT:
                self.table(b, pc, i, mprs or (mpr,), rd, hist, i.next_addr if after else None)
                return
            elif f in (RET, HALT):
                return
            to = i.target if f == JUMP else i.next_addr
            if mprs and (to >> 13 != pc >> 13 or (b, to) not in self.real):
                self.go_on(b, to, mprs, a, hist, stack)
                return
            pc = to

    def go_on(self, b, pc, mprs, a, hist, stack):
        real = [m for m in mprs if (m[pc >> 13], pc) in self.real]
        if real:
            mprs = {m[pc >> 13]: m for m in real}.values()
        for m in mprs:
            self.work.append((pc, m, a, hist, stack))

    def table(self, b, pc, i, mprs, rd, hist, base):
        mpr = next(iter(mprs))
        lo = hi = None
        if base is not None:
            pass
        elif i.mode == "iax":
            base = i.operands[0]
        else:
            z = i.operands[0]
            if z >> 8 == 0x20:
                loads = {}
                last = None
                for h in hist:
                    if h.mnemonic == "LDA" and h.mode in ("aby", "abx"):
                        last = h.operands[0]
                    elif h.mnemonic == "STA" and h.mode == "zp" and last is not None:
                        loads[h.operands[0]] = last
                        last = None
                    elif h.mnemonic == "LDA":
                        last = None
                lo, hi = loads.get(z & 0xFF), loads.get(z + 1 & 0xFF)
                if lo is not None and hi == lo + 1:
                    base = lo
        out = self.targets.setdefault((b, pc), {"table": base, "split": (lo, hi) if base is None else None, "to": []})
        if base is None:
            return
        out["to"] = []
        stop = 0x10000
        for k in range(128):
            at = base + 2 * k
            x, y = rd(at), rd(at + 1)
            if at >= stop or x is None or y is None:
                break
            t = x | y << 8
            if t < 0x4000 or t >= 0xE000 or mpr[t >> 13] not in self.ctx.bank or at in self.first[b]:
                break
            if not self.sound(mpr[t >> 13], t, mpr):
                break
            if t > base:
                stop = min(stop, t)
            out["to"].append(t)
            self.called(b, pc, t, mprs, "table")


_images = {}


def part_image(part, i):
    k = (part.dir.name, i)
    if k not in _images:
        _images[k] = part.image(i)
    return _images[k]


# places nothing calls: the boot program's start, the interrupt handlers (docs/findings.md)
FIXED = [(0x69, 0x4000), (0x69, 0x4177), (0x69, 0x4297)]


def block_hash(im, off):
    """runtime/cpu/huc6280_info.c's hu_block_hash"""
    h, n = 0x811C9DC5, 0
    while n < 64 and off < 0x2000:
        op = im[off]
        ln = MODE_LEN[OPCODES[op][1]]
        if off + ln > 0x2000:
            break
        for k in range(ln):
            h = (h ^ im[off + k]) * 0x01000193 & 0xFFFFFFFF
            n += 1
        off += ln
        if ENDS[op]:
            break
    return h


def played(d):
    """entry points that rondo.exe up to 1.6 wrote while the game was played (misses.txt: bank, address, block hash)"""
    f = WORK / "misses.txt"
    return [(int(b, 16), int(a, 16), int(h, 16)) for b, a, h in (x.split() for x in f.read_text().split("\n") if x.strip())] if f.exists() else []


def clean_walk(c, part, starts, ran, refused):
    """The walk, again without the unproven entries whose code overlaps other code. refused: those of the
    part's other contexts, (bank, pc, first bytes)."""
    reject = {(b, pc) for b, pc, by in refused if b in c.bank and c.bank[b][pc & 0x1FFF:(pc & 0x1FFF) + PREFIX] == by}
    extra = list(FIXED)
    here = [(b, pc) for b, pc, h in PLAYED if b in c.bank and block_hash(c.bank[b], pc & 0x1FFF) == h]
    w = Walk(c, part, starts, frozenset(reject), extra)
    had = len(extra)
    left = [n for n in here if n not in w.ins and w.sound(*n)]
    after = set()                         # reached from another of them without a call: inside its routine
    for b, pc in left:
        todo, got = [pc], set()
        rd = lambda a: c.bank[b][a & 0x1FFF] if a & 0xE000 == pc & 0xE000 else None
        while todo:
            q = todo.pop()
            i = decode(rd, q) if q not in got and q & 0xE000 == pc & 0xE000 else None
            if i is None:
                continue
            got.add(q)
            if i.flow in (BRANCH, JUMP):
                todo.append(i.target)
            if i.flow not in (RET, INDIRECT, JUMP, HALT):
                todo.append(i.next_addr)
        after |= {(b, q) for q in got if q != pc}
    extra += [n for n in left if n not in after]
    for n in range(6):
        if n or len(extra) != had:
            w = Walk(c, part, starts, frozenset(reject), extra)
        clash = set()
        for (b, pc), (i, m) in w.ins.items():
            for k in range(1, i.length):
                if (b, pc + k) in w.ins:
                    clash |= {(b, pc), (b, pc + k)}
        if not clash:
            return w, len(reject)
        pack = pack_walk(w, c)
        funcs, _ = cut_one(pack, set())
        new = {e for e, ns in funcs.items() if e not in ran and any(n in clash for n in ns)}
        if not new:
            return w, len(reject)
        reject |= new
        refused |= {(b, pc, bytes(c.bank[b][pc & 0x1FFF:(pc & 0x1FFF) + PREFIX])) for b, pc in new}
    return w, len(reject)


def pack_walk(w, c):
    return ({n: (i.raw, i.next_addr, i.target, i.flow, i.mnemonic, frozenset(m)) for n, (i, m) in w.ins.items()},
            w.entries, w.targets, dict(w.calls),
            {n: c.bank[n[0]][n[1] & 0x1FFF:(n[1] & 0x1FFF) + PREFIX] for n in w.ins})


PLAYED = []


def walk_part(d):
    """all contexts of one part of the trace, walked; kept in work/decomp/ctx/"""
    PLAYED[:] = played(d)
    part = Part(d)
    st = States(d, OFF["size"][0])
    starts = [(pc, b, by, im, m) for pc, b, by, im, called, n, m in part.insns if called and 0x68 <= b <= 0x87]
    ran = {(b, pc, by) for pc, b, by, im, called, n, m in part.insns}
    ran_at = {(b, pc) for b, pc, _ in ran}
    out, seen, stats, seen_k = [], set(), [], set()
    picked = pick_states(d, st)
    at = {}                               # routine -> a state taken as it was entered
    for k in range(st.count):
        at.setdefault(st.insn(k), k)
    entered = [i for i, x in enumerate(part.insns) if x[4] and 0x68 <= x[1] <= 0x87]
    refused = set()
    done = set()                          # (bank, pc, bytes) reached in some context
    while True:
        if not picked:
            # routines that ran in none of the contexts so far (their bank was replaced since)
            left = [at[i] for i in entered if i in at and at[i] not in seen_k and
                    (part.insns[i][1], part.insns[i][0], part.insns[i][2]) not in done]
            if not left:
                break
            picked = [left[0]]
        k = picked.pop(0)
        seen_k.add(k)
        c = Context(part, st, k)
        w, rejected = clean_walk(c, part, starts, ran_at, refused)
        h = hash(frozenset((n, i.raw) for n, (i, m) in w.ins.items()))
        if h in seen:
            continue
        seen.add(h)
        done |= {(n[0], n[1], i.raw) for n, (i, m) in w.ins.items()}
        out.append((d.name, c.area, k, pack_walk(w, c)))
        stats.append((c.area, len(w.ins), rejected, len(w.bad), {(n, t["table"], repr(t["split"])) for n, t in w.targets.items()}))
    with open(CTX / f"{d.name}.pickle", "wb") as f:
        pickle.dump(out, f, protocol=5)
    reached = {(n[0], n[1], v[0]) for c in out for n, v in c[3][0].items()}
    return d.name, stats, {r for r in ran if r not in reached and 0x68 <= r[0] <= 0x87}, ran


def cut_one(pack, known):
    """one context's functions, given what is known to be an entry anywhere: (pc, prefix)"""
    ins, entries, targets, calls, prefix = pack
    ent = set(e for e in entries if e in ins)
    ent |= {n for n in ins if (n[1], prefix[n]) in known}
    while True:
        owner = {}
        fresh = set()
        for e in sorted(ent):
            todo = [e]
            while todo:
                n = todo.pop()
                if n in owner:
                    if owner[n] != e and n not in ent:
                        fresh.add(n)
                    continue
                if n not in ins or (n in ent and n != e):
                    continue
                owner[n] = e
                raw, nxt, tgt, flow, mn, m = ins[n]
                nb = lambda t: next(iter(m))[t >> 13]
                if flow in (0, "seq", "call", "branch"):
                    todo.append((nb(nxt), nxt))
                if flow in ("branch", "jump") and tgt is not None:
                    todo.append((nb(tgt), tgt))
        if not fresh:
            break
        ent |= fresh
    funcs = defaultdict(list)
    for n, e in owner.items():
        funcs[e].append(n)
    return funcs, {(n[1], prefix[n]) for n in ent}


def cut_part(args):
    name, known, final, ran = args
    with open(CTX / f"{name}.pickle", "rb") as f:
        ctxs = pickle.load(f)
    ents, funcs = set(), {}
    for part, area, k, pack in ctxs:
        fs, e = cut_one(pack, known)
        ents |= e
        if not final:
            continue
        ins, entries, targets, calls, prefix = pack
        for e, ns in fs.items():
            ns = sorted(ns, key=lambda n: n[1])
            key = (e[1], hashlib.sha1(b"".join(n[1].to_bytes(2, "little") + ins[n][0] for n in ns)).hexdigest()[:8])
            f = funcs.setdefault(key, {"pc": e[1], "banks": set(), "ins": [(n[1], ins[n][0]) for n in ns], "calls": {}, "targets": {},
                                       "contexts": [], "mprs": set(), "kinds": set(), "ran": False})
            f["banks"].add(e[0])
            f["contexts"].append((part, k, area))
            f["kinds"].add(entries.get(e, "tail"))
            f["mprs"] |= ins[e][5]
            f["ran"] |= (e[0], e[1], ins[e][0]) in ran
            for n in ns:
                if n in calls:
                    f["calls"].setdefault(n[1], set()).update(calls[n])
                if n in targets:
                    f["targets"][n[1]] = targets[n]
    return ents - known, funcs


def merge(into, funcs):
    for k, f in funcs.items():
        g = into.get(k)
        if g is None:
            into[k] = f
            continue
        g["banks"] |= f["banks"]
        g["contexts"] += f["contexts"]
        g["kinds"] |= f["kinds"]
        g["mprs"] |= f["mprs"]
        g["ran"] |= f["ran"]
        for n, c in f["calls"].items():
            g["calls"].setdefault(n, set()).update(c)
        for n, t in f["targets"].items():
            if len(t["to"]) > len(g["targets"].get(n, {"to": ()})["to"]):
                g["targets"][n] = t


def add_part(args):
    """The routines one recording adds: those listed for it, [(bank, pc, mappings, state)], or whatever ran
    there. have: pc -> the routines the map has there, (key, instructions). Also where those are that the new
    ones go to: key -> contexts."""
    d, listed, have = args
    part = Part(d)
    st = States(d, OFF["size"][0])
    starts = [(pc, b, by, im, m) for pc, b, by, im, called, n, m in part.insns if called and 0x68 <= b <= 0x87]
    ran_at = {(b, pc) for pc, b, by, im, called, n, m in part.insns}
    old = {(pc, raw) for fs in have.values() for _, ins in fs for pc, raw in ins}
    fresh = {(b, pc, by) for pc, b, by, im, called, n, m in part.insns if (pc, by) not in old and 0x68 <= b <= 0x87}
    if listed:
        picked = sorted({k for _, _, _, k in listed})
    else:
        at = {}
        for k in range(st.count):
            at.setdefault(st.insn(k), k)
        picked = pick_states(d, st) + [at[i] for i, x in enumerate(part.insns) if x[4] and i in at and (x[1], x[0], x[2]) in fresh]
    funcs, refused, done, used = {}, set(), set(), defaultdict(set)
    for k in dict.fromkeys(picked):
        c = Context(part, st, k)
        now = {(b, pc): ms for b, pc, ms, kk in listed if kk == k}
        if not listed and not {(b, pc) for b, pc, by in fresh - done if c.bank[b][pc & 0x1FFF:(pc & 0x1FFF) + len(by)] == by}:
            continue
        w = Walk(c, part, starts, extra=FIXED, known=now) if listed else clean_walk(c, part, starts, ran_at, refused)[0]
        is_old = lambda n: [key for key, ins in have.get(n[1], ()) if all((n[0], pc) in w.ins and w.ins[n[0], pc][0].raw == raw
                                                                          for pc, raw in ins if pc >> 13 == n[1] >> 13)]
        heads = set(now) if listed else {e for e in w.entries if e in w.ins and not is_old(e) and
                                    (e in ran_at and (e[0], e[1], w.ins[e][0].raw) in fresh or c.area[0] in (9, 10) and e[0] == 0x6B)}
        inside = {(n[0], pc) for n in w.ins for key, ins in have.get(n[1], ()) if key in is_old(n) for pc, raw in ins}
        while True:                       # an end two of them share is a routine of its own, unless it is in an old one
            bodies, owner, fresh_heads = {}, {}, set()
            for e in sorted(heads):
                todo, body = [e], bodies.setdefault(e, set())
                while todo:
                    n = todo.pop()
                    if n in body or n not in w.ins or n != e and (n in heads or is_old(n)):
                        continue
                    if owner.setdefault(n, e) != e and n not in inside:
                        fresh_heads.add(n)
                        continue
                    body.add(n)
                    i, m = w.ins[n]
                    nb = lambda t: next(iter(m))[t >> 13]
                    if i.flow in (0, "seq", CALL, BRANCH):
                        todo.append((nb(i.next_addr), i.next_addr))
                    if i.flow in (BRANCH, JUMP) and i.target is not None:
                        todo.append((nb(i.target), i.target))
            if not fresh_heads:
                break
            heads |= fresh_heads
        for e, body in bodies.items():
            if not body:
                continue
            for n in body:
                i, m = w.ins[n]
                nb = next(iter(m))
                for t in {*w.calls.get(n, ()), (nb[i.next_addr >> 13], i.next_addr), *([(nb[i.target >> 13], i.target)] if i.target else [])}:
                    for g in is_old(t) if t not in body else ():
                        used[g].add((d.name, k, c.area))
            done |= {(n[0], n[1], w.ins[n][0].raw) for n in body}
            ns = sorted(body, key=lambda n: n[1])
            ins = [(n[1], w.ins[n][0].raw) for n in ns]
            key = (e[1], hashlib.sha1(b"".join(pc.to_bytes(2, "little") + raw for pc, raw in ins)).hexdigest()[:8])
            f = {"pc": e[1], "banks": {e[0]}, "ins": ins, "calls": {}, "targets": {}, "contexts": [(d.name, k, c.area)], "mprs": set(w.ins[e][1]),
                 "kinds": {w.entries.get(e, "table" if e in now else "tail")}, "ran": (e[0], e[1], w.ins[e][0].raw) in {(b, pc, by) for pc, b, by, *_ in part.insns},
                 "again": sum(x in old for x in ins)}
            for n in ns:
                if n in w.calls:
                    f["calls"][n[1]] = set(w.calls[n])
                if n in w.targets:
                    f["targets"][n[1]] = w.targets[n]
            merge(funcs, {key: f})
    return d.name, funcs, len(fresh), len(fresh - done), used


def add(names):
    """what is said at --add"""
    funcs = pickle.loads((WORK / "map.pickle").read_bytes())
    have = defaultdict(list)
    for k, f in funcs.items():
        have[f["pc"]].append((k, f["ins"]))
    listed = defaultdict(list)
    ids = {f"{b:02X}_{k[0]:04X}_{k[1][:4]}": f for k, f in funcs.items() for b in f["banks"]}
    who = {}
    for line in (CONFIG / "more_code.tsv").read_text(encoding="utf-8").split("\n"):
        if not line or line[0] == "#":
            continue
        place, h, owner = line.split("\t")[:3]
        b, pc = (int(x, 16) for x in place.split(":"))
        who[pc, h] = owner
        for part, k, area in {c[0]: c for c in reversed(ids[owner]["contexts"])}.values():
            listed[part].append((b, pc, h, k, [m for m in ids[owner]["mprs"] if m[pc >> 13] == b]))
    jobs = []
    for part, xs in listed.items():
        pt, st = Part(TRACE / part), States(TRACE / part, OFF["size"][0])
        there = [(b, pc, ms, k) for b, pc, h, k, ms in xs if ms and block_hash(Context(pt, st, k).bank[b], pc & 0x1FFF) == int(h, 16)]
        if there:
            jobs.append((TRACE / part, there, dict(have)))
    jobs += [(TRACE / n, [], dict(have)) for n in names]
    new, used = {}, defaultdict(set)
    with Pool(JOBS) as pool:
        for name, fs, fresh, left, us in pool.imap_unordered(add_part, jobs):
            merge(new, fs)
            for k, cs in us.items():
                used[k] |= cs
            if name in names:
                print(f"{name}: {fresh} instructions that ran are not in the map; {left} of them in no routine found now")
    new = {k: f for k, f in new.items() if k not in funcs}
    for k, f in sorted(new.items()):
        again = f.pop("again")
        print(f"  {min(f['banks']):02X}_{k[0]:04X}_{k[1][:4]}  {len(f['ins'])} instructions" + (f", {again} of them other routines' too" if again else ""))
    merge(funcs, new)
    for k, cs in used.items():
        funcs[k]["contexts"] += sorted(cs - set(funcs[k]["contexts"]))
    for (pc, h), owner in who.items():               # its caller knows it
        f = ids[owner]
        if f["targets"] and not any(t["to"] for t in f["targets"].values()):
            continue                             # nothing is known of its table: it stays one with its copies elsewhere
        for b, p in {(b, k[0]) for k, g in new.items() if k[0] == pc for b in g["banks"]}:
            for at in f["targets"] or [q for q, raw in f["ins"] if raw[0] in (0x20, 0x4C) and raw[1] | raw[2] << 8 == pc]:
                f["calls"].setdefault(at, set()).add((b, p))
    with open(WORK / "map.pickle", "wb") as f:
        pickle.dump(funcs, f, protocol=5)
    print(f"{len(new)} routines added: {len(funcs)}")


def main():
    if sys.argv[1:2] == ["--add"]:
        return add(sys.argv[2:])
    CTX.mkdir(exist_ok=True)
    t0 = time.time()
    ds = parts()
    with Pool(JOBS) as pool:
        ran, miss, tables, n_ctx = {}, set(), set(), 0
        for name, stats, m, r in pool.imap_unordered(walk_part, ds):
            ran[name] = r
            miss |= m
            n_ctx += len(stats)
            for area, n, rej, bad, un in stats:
                tables |= un
        everything = set().union(*ran.values())
        miss = {x for x in miss}
        print(f"walked {n_ctx} contexts in {time.time() - t0:.0f} s")
        known, rounds = set(), 0
        while True:
            new = set().union(*(e for e, _ in pool.imap_unordered(cut_part, [(d.name, known, False, None) for d in ds])))
            rounds += 1
            if not new:
                break
            known |= new
        funcs = {}
        for _, fs in pool.imap_unordered(cut_part, [(d.name, known, True, ran[d.name]) for d in ds]):
            merge(funcs, fs)
        print(f"cut into functions in {rounds} rounds, {time.time() - t0:.0f} s")
    ran_in = {(b, f["pc"] >> 13) for f in funcs.values() if f["ran"] or "played" in f["kinds"] for b in f["banks"]}
    stray = [k for k, f in funcs.items() if not any((b, f["pc"] >> 13) in ran_in for b in f["banks"])]
    print(f"dropped {len(stray)} unproven functions ({sum(len(funcs[k]['ins']) for k in stray)} instructions) in banks where nothing ran")
    for k in stray:
        del funcs[k]
    size = sum(sum(len(b) for _, b in f["ins"]) for f in funcs.values())
    code = {(pc, raw) for f in funcs.values() for pc, raw in f["ins"]}
    got = {(b, pc, raw) for f in funcs.values() for pc, raw in f["ins"] for b in f["banks"]}
    lost = {x for x in everything if x not in got and 0x68 <= x[0] <= 0x87}
    print(f"{len(funcs)} functions, {size} bytes, {sum(len(f['ins']) for f in funcs.values())} instructions; {sum(f['ran'] for f in funcs.values())} of them ran")
    print(f"distinct (address, instruction): {len(code)}, {sum(len(r) for _, r in code)} bytes")
    print(f"ran but in no function: {len(lost)} of {len(everything)} instructions; e.g. {[f'{b:02X}:{p:04X}' for b, p, _ in sorted(lost)[:16]]}")
    un = {(n, s) for n, t, s in tables if t is None}
    print(f"jumps through a pointer whose table is not known: {len(un)}; {[f'{b:02X}:{p:04X} {s}' for (b, p), s in sorted(un)[:24]]}")
    with open(WORK / "map.pickle", "wb") as f:
        pickle.dump(funcs, f, protocol=5)
    print(f"{time.time() - t0:.0f} s")


if __name__ == "__main__":
    main()
