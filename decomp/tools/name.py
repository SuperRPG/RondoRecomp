"""Gives names to functions and to the work RAM; several people may do so at the same time.

    python decomp/tools/name.py fn ID NAME [ID NAME...]        ID: 70_BB2B_6314 or f_70_BB2B_6314, or a name it has already
    python decomp/tools/name.py ram ADDRESS COUNT NAME WHAT    in hex; NAME with a dot: a member of that structure (config/ram.tsv)
    python decomp/tools/name.py show WORD...                   what a name, an id or an address is

Everything uses the names at once (names.h, ram.h). A name that is given twice, or that C or the headers use, is turned down."""
import os
import re
import sys
import time
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from draft import LIFTED, ram_rows, write_ram_h  # noqa: E402
from lift import Names  # noqa: E402
from tracedata import ROOT, WORK, patiently, put  # noqa: E402

FUNCTIONS, RAM = ROOT / "decomp/config/functions.tsv", ROOT / "decomp/config/ram.tsv"
LOCK = WORK / "names.lock"
C = set("auto break case char const continue default do double else enum extern float for goto if inline int long register return short "
        "signed sizeof static struct switch typedef union unsigned void volatile while bool true false NULL main near far".split())


class Locked:
    def __enter__(self):
        for _ in range(1500):
            try:
                self.f = os.open(LOCK, os.O_CREAT | os.O_EXCL)
                return
            except (FileExistsError, PermissionError):
                time.sleep(0.02)
        sys.exit(f"{LOCK} has been there for half a minute: is another name.py stuck?")

    def __exit__(self, *_):
        os.close(self.f)
        patiently(lambda: os.unlink(LOCK))


def headers():
    """the words decomp/include has as names already"""
    text = "".join(patiently(p.read_text) for p in (ROOT / "decomp/include").glob("*.h"))
    text += patiently((LIFTED / "lifted.h").read_text)
    return set(re.findall(r"#define (\w+)", text)) | set(re.findall(r"\b(\w+)\(", text)) | {q for _, _, n, _ in ram_rows() for q in n.split(".")}


def functions(pairs):
    names, taken = Names(), headers()
    given, before = dict(names.fn), {i: list(ns) for i, ns in names.before.items()}
    known = set(re.findall(r"\bf_(\w\w_\w{4}_\w{4})\(", patiently((LIFTED / "lifted.h").read_text)))
    for i, name in pairs:
        i = names.id.get(i, i[2:] if i.startswith("f_") else i)
        other = next((k for k, n in given.items() if (n == name or name in before.get(k, ())) and k != i), None)
        if i not in known:
            print(f"{i}: no such function")
        elif not re.fullmatch(r"[a-z]\w*", name) or name in C or name.startswith("f_"):
            print(f"{name}: not a good name")
        elif other:
            print(f"{name}: {other} has it already")
        elif name in taken and given.get(i) != name:
            print(f"{name}: the headers use it already")
        else:
            if i in given and given[i] != name:
                print(f"{given[i]} is now {name}")
                before.setdefault(i, []).append(given[i])
            given[i] = name
            before[i] = [n for n in before.get(i, []) if n != name]
    head = [r for r in patiently(FUNCTIONS.read_text).split("\n") if r.startswith("#")]
    put(FUNCTIONS, "\n".join(head + [f"{i}\t{n}" + (f"\t{' '.join(before[i])}" if before.get(i) else "") for i, n in sorted(given.items())]) + "\n")
    Names().write_header(LIFTED / "names.h")


def ram(address, count, name, what):
    a, n = int(address, 16), int(count, 16)
    rows = ram_rows()
    for b, m, other, _ in rows:
        if other == name and b != a:
            return print(f"{name}: {b:04X} has it already")
        if a < b + m and b < a + n and b != a:
            return print(f"{a:04X}: part of {other}, {b:04X}")
    group, _, own = name.rpartition(".")
    alone = {r[2] for r in rows if "." not in r[2]}
    groups = {r[2].split(".")[0] for r in rows if "." in r[2]}
    if not any(r[2] == name for r in rows) and (own in Names().id or own in alone | groups or group in alone or not group and own in headers()):
        return print(f"{name}: used already")
    if not re.fullmatch(r"[a-z]\w*(\.[a-z]\w*)?", name) or set(name.split(".")) & C or not 0x2000 <= a < 0x4000:
        return print(f"{address} {name}: not a good name")
    text = patiently(RAM.read_text).split("\n")
    head = [r for r in text if r.startswith("#")]
    keep = {b: r for r in text if r and r[0] != "#" for b in [int(r.split("\t")[0], 16)]}
    keep[a] = f"{a:04X}\t{n:X}\t{name}" + (f"\t{what}" if what else "")
    was = "\n".join(text)
    put(RAM, "\n".join(head + [keep[b] for b in sorted(keep)]) + "\n")
    try:
        write_ram_h()
    except SystemExit as e:
        put(RAM, was)
        write_ram_h()
        print(e)


def show(words):
    names = Names()
    for w in words:
        i = w[2:] if w.startswith("f_") else w
        for k, n in names.fn.items():
            if i in (k, n) or len(i) == 4 and k[3:7] == i:
                print(k, n)
        for a, n, name, what in ram_rows():
            if name == w or re.fullmatch(r"[23][0-9A-Fa-f]{3}", w) and a <= int(w, 16) < a + n:
                print(f"{a:04X} {name}{f'[0x{n:X}]' if n > 1 else ''}: {what}")


def main():
    what, *args = sys.argv[1:] or [""]
    if what == "show":
        return show(args)
    if what == "fn" and args and len(args) % 2 == 0:
        with Locked():
            return functions(list(zip(args[::2], args[1::2])))
    if what == "ram" and len(args) in (3, 4):
        with Locked():
            return ram(*args[:3], args[3] if len(args) > 3 else "")
    print(__doc__)


if __name__ == "__main__":
    main()
