"""Who calls a function, what it calls, where it is, which objects it is of.

    python decomp/tools/who.py NAME-OR-ID...        a name, f_70_BB2B_6314, 70_BB2B_6314 or an address: BB2B
    python decomp/tools/who.py --draft DRAFT        each function of a draft
    python decomp/tools/who.py --left DRAFT...      its functions that aren't in decomp/src yet
    python decomp/tools/who.py --ram ADDRESS        which functions read or write it: 3BD3"""
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from draft import DRAFT, ram_names  # noqa: E402
from lift import DEFINED, Names  # noqa: E402
from program import program  # noqa: E402
from tracedata import ROOT  # noqa: E402


def main():
    names, fs = Names(), program()
    of = {f.id: f for f in fs}
    file = {}
    for p in [*DRAFT.glob("*.c"), *(ROOT / "decomp/src").rglob("*.c")]:
        for n in DEFINED.findall(p.read_text(encoding="utf-8")):
            file[names.symbol(n)[2:]] = p.name if p.parent == DRAFT else str(p.relative_to(ROOT / "decomp/src")).replace("\\", "/")
    kinds, by = defaultdict(list), defaultdict(set)
    for r in (ROOT / "decomp/config/objects.tsv").read_text().split("\n"):
        if r and r[0] != "#":
            t, areas, k, i = r.split("\t")[:4]
            kinds[i].append(f"{t} {k}")
    for f in fs:
        for ts in [*f.calls.values(), *f.targets.values()]:
            for g in ts:
                by[g.id].add(f.id)
    shown = lambda i: f"{names.fn.get(i, 'f_' + i)} ({file.get(i, '?')})"
    args = sys.argv[1:]
    if args[:1] == ["--ram"]:
        a, known = int(args[1], 16), ram_names()
        name, k = known.get(a, (None, None))
        forms = [rf"\b[AB]_{a:04X}\b"] + ([re.escape(name) + (rf"\[(?:HERO|{k}|0x{k:X}|\w*[a-z]\w*(?: \+ {k})?)\]" if k is not None else r"\b")] if name else [])
        for p in [*sorted(DRAFT.glob("*.c")), *sorted((ROOT / "decomp/src").rglob("*.c"))]:
            now = ""
            for n, l in enumerate(p.read_text(encoding="utf-8").split("\n"), 1):
                if m := re.match(r"(?:[a-z]\w* )+\*?(\w+)\([^;]*\)$", l):
                    now = m[1]
                if re.search("|".join(forms), l):
                    print(f"{p.name}:{n} {names.shown(now)}: {l.strip()}")
        return
    if args[:1] == ["--left"]:
        for d in args[1:]:
            fns = DEFINED.findall((DRAFT / f"{d.removesuffix('.c')}.c").read_text(encoding="utf-8"))
            left = [n for n in fns if names.symbol(n) not in names.by_hand]
            print(f"{d}: {len(left)} of {len(fns)} left", *(names.shown(names.symbol(n)) for n in left[:60]))
        return
    if args[:1] == ["--draft"]:
        args = DEFINED.findall((DRAFT / f"{args[1].removesuffix('.c')}.c").read_text(encoding="utf-8"))
    for w in args:
        i = names.symbol(w)
        i = i[2:] if i.startswith("f_") else i
        for f in [of[i]] if i in of else [f for f in fs if f.id[3:7] == i.upper()]:
            print(f"f_{f.id}", names.fn.get(f.id, ""), f"in {file.get(f.id, '?')}", f"at {', '.join(sorted({f'{p[0]:04X}' for p in f.places}))}")
            if kinds[f.id]:
                print("   object:", "; ".join(kinds[f.id][:12]))
            calls = sorted({g.id for ts in [*f.calls.values(), *f.targets.values()] for g in ts})
            for what, ids in (("called by", sorted(by[f.id])), ("calls", calls)):
                print(f"   {what}:", ", ".join(shown(q) for q in ids[:14]) + (f" and {len(ids) - 14} more" if len(ids) > 14 else "") if ids else "nothing known")


if __name__ == "__main__":
    main()
