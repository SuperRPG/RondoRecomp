"""Writes the functions not in decomp/src yet as drafts to work on, one file for each kind of object or stretch of a bank.

    python decomp/tools/draft.py            all of them into work/decomp/draft (never in the repo)
    python decomp/tools/draft.py --all      of what is in decomp/src too, which check.py --mine compares it with
    python decomp/tools/draft.py --ram      only include/ram.h, from config/ram.tsv

A draft is what lift.py makes of the code, with the RAM's names, words written as words, the routines of each table named
beside it, and the locals' names shortened. GUIDE.md has how it becomes source."""
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from lift import Names, call_form, everything, for_wide  # noqa: E402
import scratch  # noqa: E402
from plainer import layout, local_cells, plainer  # noqa: E402
from program import program  # noqa: E402
from tracedata import ROOT, WORK, patiently, put  # noqa: E402

DRAFT = WORK / "draft"
LIFTED = WORK / "gen" / "lifted"


# ---- the RAM ---------------------------------------------------------------------------------------------

def ram_rows():
    out = []
    for r in patiently((ROOT / "decomp/config/ram.tsv").read_text).split("\n"):
        if r and r[0] != "#":
            q = r.split("\t")
            out.append((int(q[0], 16), int(q[1], 16) if len(q) > 1 else 1, q[2], q[3] if len(q) > 3 else ""))
    return out


def write_ram_h():
    groups, alone = defaultdict(list), []
    for a, n, name, what in ram_rows():
        if "." in name:
            groups[name.split(".")[0]].append((a, n, name.split(".")[1], what))
        else:
            alone.append((a, n, name, what))
    out = ["/* The game's work RAM. Written by tools/draft.py --ram from config/ram.tsv: change that. */", "#pragma once", '#include "game.h"', ""]
    for a, n, name, what in alone:
        if what:
            out.append(f"/* {what} */")
        out.append(f"#define {name} {'(*' if n == 1 else ''}at_ram(0x{a & 0x1FFF:04X}){')' if n == 1 else ''}")
    use = [""]
    for g, rows in groups.items():
        rows.sort()
        base = rows[0][0]
        kind = "Ram" + "".join(q.capitalize() for q in g.split("_"))
        out += ["", "typedef struct {"]
        at = base
        for a, n, name, what in rows:
            if a < at:
                raise SystemExit(f"ram.tsv: {g}.{name} overlaps")
            if a > at:
                out.append(f"    u8 at_{at:04X}[0x{a - at:X}];")
            text = f"    u8 {name}{'' if n == 1 else f'[0x{n:X}]' if n > 9 else f'[{n}]'};"
            out.append(f"{text:<36}/* {a:04X}{': ' + what if what else ''} */")
            at = a + n
        out += [f"}} {kind};", f'_Static_assert(sizeof({kind}) == 0x{at - base:X}, "{g}");']
        use.append(f"#define {g} (*({kind} *)at_ram(0x{base & 0x1FFF:04X}))")
    out += use
    out.append("")
    put(ROOT / "decomp/include/ram.h", "\n".join(out))


def ram_names():
    """address -> (name, index or None)"""
    out = {}
    for a, n, name, _ in ram_rows():
        for k in range(n):
            out[a + k] = (name, None if n == 1 else k)
    return out


def bracket(s, i):
    """the end of what opens at i"""
    d = 0
    for k in range(i, len(s)):
        d += s[k] in "([{"
        d -= s[k] in ")]}"
        if d == 0:
            return k
    raise ValueError(s[i:i + 80])


OBJ = range(0x2750, 0x3B40)
OBJ_NAMES = {}


def plus(e, n):
    if n and re.search(r"[|&^?]|<<|>>|[<>=]=?", re.sub(r"\([^()]*(\([^()]*(\([^()]*\)[^()]*)*\)[^()]*)*\)|\[[^][]*\]", "", e)):
        e = f"({e})"
    return e if n == 0 else f"{e} - {-n}" if n < 0 else f"{e} + {n}" if n < 10 else f"{e} + 0x{n:X}"


def name_ram(t, names):
    """A_ and B_ to the names"""
    out, i = [], 0
    for m in iter(lambda: re.compile(r"\b([AB])_([23][0-9A-F]{3})\b").search(t, i), None):
        a = int(m[2], 16)
        out.append(t[i:m.start()])
        i = m.end()
        if 0x2740 <= a < 0x2750 and m[1] == "A" and t[i:i + 1] == "[":      # the slots before x
            end = bracket(t, i)
            out.append(f"obj.kind[{name_ram(t[i + 1:end], names)} - {0x2750 - a}]")
            i = end + 1
            continue
        if a not in names:
            out.append(m[0])
            continue
        name, k = names[a]
        if m[1] == "B":
            slot = "HERO" if name.startswith("obj.") and k == 0 else str(k) if k is not None and k < 10 else f"0x{k:X}" if k is not None else ""
            out.append(name + (f"[{slot}]" if k is not None else ""))
            continue
        if t[i:i + 1] == "[":
            end = bracket(t, i)
            inside = name_ram(t[i + 1:end], names)
            i = end + 1
            if k is not None and k >= 0x48 and name.startswith("obj.") and names.get(a + 0x58 - k, ("",))[0].startswith("obj."):
                name, k = names[a + 0x58 - k][0], k - 0x58        # the slot before x, of what comes next in memory
            out.append(f"(&{name})[{inside}]" if k is None else f"{name}[{plus(inside, k)}]")
        else:
            out.append(f"&{name}" if k is None else name if k == 0 else f"&{name}[{k}]")
    out.append(t[i:])
    return "".join(out)


# ---- the text --------------------------------------------------------------------------------------------

POINTERS = {0x2000 + k for k in range(0, 0x18)} | {0x207E, 0x20F8, 0x20FA, 0x20FC, 0x20FE, 0x205C, 0x2055, 0x2053, 0x26D0}
PAIRS = {"A_2D80": ("speed_x", "A_2DD8"), "A_2E30": ("speed_y", "A_2E88")}
PLACES = {"A_2B70": ("x", "A_2BC8"), "A_2C78": ("y", "A_2CD0")}
V = r"[a-z]\w*"


def number(s):
    return int(s, 0) if re.fullmatch(r"0x[0-9A-F]+|\d+", s) else None


def uses(lines, v):
    return sum(len(re.findall(rf"(?<!\w){v}\b", l)) for l in lines)


def word(hi, lo):
    v = hi << 8 | lo
    return f"-0x{0x10000 - v:04X}" if v >= 0x8000 else f"0x{v:04X}" if v else "0"


def fold(lines):
    """pairs of lines that are one step"""
    out, i, n = [], 0, len(lines)
    pad = lambda l: l[:len(l) - len(l.lstrip())]
    while i < n:
        l = lines[i]
        two = l + "\n" + lines[i + 1] if i + 1 < n else l
        p = pad(l)
        # a pointer or word in two bytes: constants
        m = re.fullmatch(r" *B_(\w{4}) = (0x[0-9A-F]+|\d+);\n *B_(\w{4}) = (0x[0-9A-F]+|\d+);", two)
        if m and pad(lines[i + 1]) == p:
            a, b = int(m[1], 16), int(m[3], 16)
            v, w = number(m[2]), number(m[4])
            if abs(a - b) == 1 and min(a, b) in POINTERS and min(a, b) % 2 == (min(a, b) in (0x2055, 0x2053)) and v < 256 and w < 256:
                hi, lo = (w, v) if a < b else (v, w)
                if hi or lo == 0:
                    out.append(f"{p}SET16(B_{min(a, b):04X}, 0x{hi << 8 | lo:04X});" if hi or lo else f"{p}SET16(B_{min(a, b):04X}, 0);")
                    i += 2
                    continue
        # the same, read from two places after each other
        m = re.fullmatch(r" *B_(\w{4}) = rd\((.*)\);\n *B_(\w{4}) = rd\((.*)\);", two)
        if m and pad(lines[i + 1]) == p:
            a, b = int(m[1], 16), int(m[3], 16)
            lo, hi = (m[2], m[4]) if a < b else (m[4], m[2])
            first = f"B_{a:04X}"
            if abs(a - b) == 1 and min(a, b) in POINTERS and next_to(lo, hi) and first not in m[4]:
                out.append(f"{p}SET16(B_{min(a, b):04X}, rd16({lo}));")
                i += 2
                continue
        # an object's speed or place
        m = re.fullmatch(r" *(A_\w{4})\[([\w +]+)\] = (.*);\n *(A_\w{4})\[([\w +]+)\] = (.*);", two)
        if m and pad(lines[i + 1]) == p and m[2] == m[5]:
            done = False
            for table in (PAIRS, PLACES):
                for h, (what, low) in table.items():
                    if {m[1], m[4]} != {h, low}:
                        continue
                    hi, lo = (m[3], m[6]) if m[1] == h else (m[6], m[3])
                    if number(hi) is not None and number(lo) is not None:
                        out.append(f"{p}set_{what}({m[2]}, {word(number(hi), number(lo))});")
                        done = True
                    elif (q := re.fullmatch(r"rd\((.*)\)\n?", lo)) and (r := re.fullmatch(r"rd\((.*)\)", hi)) and balanced(q[1]) and balanced(r[1]):
                        if next_to(q[1], r[1]):
                            out.append(f"{p}set_{what}({m[2]}, rd16({q[1]}));")
                            done = True
                        elif next_to(r[1], q[1]):
                            out.append(f"{p}set_{what}({m[2]}, rd16_high_first({r[1]}));")
                            done = True
            if done:
                i += 2
                continue
        # a sum of two bytes each: t = low + E; low = t; high += t >> 8
        if i + 2 < n:
            three = two + "\n" + lines[i + 2]
            m = re.fullmatch(r" *(t\d+) = (A_\w{4})\[([\w +]+)\] \+ ([^;]*);\n *(A_\w{4})\[([\w +]+)\] = (t\d+);\n *(A_\w{4})\[([\w +]+)\] (?:\+= (t\d+) >> 8|= (.*) \+ \((t\d+) >> 8\));", three)
            if m and m[1] == m[7] and m[1] in (m[10], m[12]) and m[2] == m[5] and m[3] == m[6] == m[9] and uses(lines, m[1]) == 4 and pad(lines[i + 1]) == pad(lines[i + 2]) == p:
                for table in (PAIRS, PLACES):
                    for h, (what, low) in table.items():
                        if (m[8], m[2]) == (h, low):
                            add = None
                            if m[10]:
                                add = m[4]
                            elif number(m[4]) is not None and (q := re.fullmatch(rf"{h}\[{re.escape(m[3])}\] \+ (0x[0-9A-F]+|\d+)", m[11])):
                                add = word(number(q[1]), number(m[4]))
                            elif (q := re.fullmatch(rf"{h}\[{re.escape(m[3])}\] \+ rd\((.*)\)", m[11])) and (r := re.fullmatch(r"rd\((.*)\)", m[4])) and next_to(r[1], q[1]):
                                add = f"rd16({r[1]})"
                            if add is not None and h not in add and "t" + m[1][1:] not in add:
                                out.append(f"{p}add_{what}({m[3]}, {add});")
                                i += 3
                                break
                    else:
                        continue
                    break
                else:
                    out.append(l)
                    i += 1
                continue
        out.append(l)
        i += 1
    return out


BASES = [0x2B70, 0x2BC8, 0x2C20, 0x2C78, 0x2CD0, 0x2D28, 0x2D80, 0x2DD8, 0x2E30, 0x2E88]


def slots(l):
    """places and speeds of a slot beside x, of the hero and of fixed slots, all as A_field[slot]"""
    def one(m):
        a = int(m[2], 16)
        base = next((b for b in BASES if b <= a < b + 0x58), None)
        if base is None:
            return m[0]
        k = a - base
        if m[1] == "B":
            return f"A_{base:04X}[{'HERO' if k == 0 else k if k < 10 else f'0x{k:02X}'}]"
        return f"A_{base:04X}[{m[3]} + {k if k < 10 else f'0x{k:X}'}]" if k and m[3] else m[0]
    return re.sub(r"\b(B)_(\w{4})()\b|\b(A)_(\w{4})\[(\w+)\]", lambda m: one([m[0], m[1], m[2], ""] if m[1] else [m[0], m[4], m[5], m[6]]), l)


def even(lines):
    """(u8)(v + 1) of an even v is v + 1"""
    for v in {m[1] for l in lines for m in re.finditer(r"\(u8\)\((\w+) \+ 1\)", l)}:
        sets = [l for l in lines if re.search(rf"(?<![\w.]){v} [-+*/|&^]?=(?!=)|(?:\+\+|--){v}\b|\b{v}(?:\+\+|--)|&{v}\b", l) or l and not l[0].isspace() and re.search(rf"\bu8 {v}\b", l)]
        if len(sets) == 1 and re.fullmatch(rf" *{v} = [^;?]* << [1-7];", sets[0]) and balanced(sets[0]):
            lines = [l.replace(f"(u8)({v} + 1)", f"{v} + 1") for l in lines]
    return lines


def balanced(s):
    d = 0
    for c in s:
        d += c == "("
        d -= c == ")"
        if d < 0:
            return False
    return d == 0


START = re.compile(r"(?:(table\d)(?: \+ (?=0x|\d))?)?(0x[0-9A-F]+\b|(?<=\+ )\d+\b)?(.*)")


def next_to(lo, hi):
    """is hi the address after lo?"""
    if not balanced(lo) or not balanced(hi):
        return False
    m, w = START.fullmatch(lo), START.fullmatch(hi)
    after = m and w and (m[1] or "") == (w[1] or "") and int(w[2] or "0", 0) == int(m[2] or "0", 0) + 1
    if after and m[3] == w[3]:
        return True
    q = re.fullmatch(r"0x0001 \+ (.*)", hi)
    if q and q[1] == lo:
        return True
    return False


def tables(lines):
    """through a table: v = E << 1; SET16(p, rd16(T + v))"""
    out = list(lines)
    i = 0
    while i + 1 < len(out):
        m = re.fullmatch(r"( *)(\w+) = (.*) << 1;", out[i])
        w = m and re.fullmatch(rf" *SET16\((B_\w+), rd16\((.*?) \+ {m[2]}\)\);", out[i + 1])
        if not (m and w):
            i += 1
            continue
        e = m[3]
        if e.startswith("(") and bracket(e, 0) == len(e) - 1:
            e = e[1:-1]
        elif not re.fullmatch(r"[\w.]+(\[\w+\])?", e):
            e = e if " " not in e or re.fullmatch(r"[^ ]+ [-+] \w+", e) else None
        if e is None:
            i += 1
            continue
        left = uses(out, m[2])
        keep = left - 2 - sum(1 for l in out if re.match(r"    (u8|int|bool) ", l) and re.search(rf"\b{m[2]}\b", l) and l.endswith(";") and "=" not in l)
        line = f"{m[1]}SET16({w[1]}, nth({w[2]}, {e}));"
        if keep > 0 and not (keep == 1 and re.fullmatch(r"[\w.]+(\[\w+\])?", e) and i + 2 < len(out) and re.search(rf"\.y = {m[2]}\b", out[i + 2])):
            out[i:i + 2] = [out[i], line]
            i += 2
            continue
        if keep == 1:
            out[i + 2] = re.sub(rf"\.y = {m[2]}\b", f".y = {e} << 1", out[i + 2])
        out[i:i + 2] = [line]
        i += 1
    return out


ANIMATE = "f_6A_618A_d377"


def calls(lines):
    """the calls made most, in their plainer forms"""
    out = lines[:1]
    for l in lines[1:]:
        if re.fullmatch(r" *f_69_44E0_b3bf\(\);", l):
            continue
        l = l.replace("f_69_405D_7b08(", "f_69_59ED_43a0(")
        l = re.sub(r"f_6A_6184_d8dc\((\w+), (\w+)\)", r"f_6A_615F_c0eb(\2, \1)", l)
        l = re.sub(rf"{ANIMATE}\((\w+), NULL, NULL\)", r"animate(\1, PTR(B_2010))", l)
        l = re.sub(rf"^( *){ANIMATE}\((\w+), NULL, &(\w+)\);", r"\1\3 = animation_ended(\2, PTR(B_2010));", l)
        out.append(l)
    done = []
    for l in out:                         # the pictures' address goes along
        if done and "PTR(B_2010)" in l and "animat" in l and (m := re.fullmatch(r" *SET16\(B_2010, (.*)\);", done[-1])):
            done.pop()
            l = l.replace("PTR(B_2010)", m[1])
        elif done and (m := re.fullmatch(r" *SET16\(B_2000, (.*)\);", done[-1])) and (re.match(r" *(call_at\w*|regs = call_regs)\(PTR\(B_2000\)", l) and l.count("B_2000") == 1):
            done.pop()
            l = l.replace("PTR(B_2000)", f"go({m[1]})", 1)
        done.append(l)
    return done


def decl(lines):
    """where a declaration line is"""
    return [i for i, l in enumerate(lines[1:], 1) if re.fullmatch(r"    (u8|u16|int|bool|Regs) [\w, ]+;", l)]


def results(lines):
    """v = f(...); if (v) -> if (f(...))"""
    i = 0
    lines = list(lines)
    while i + 1 < len(lines):
        m = re.fullmatch(r"( *)(\w+) = (\w+\(.*\));", lines[i])
        if m and m[2] != "regs" and balanced(m[3]) and not m[3].startswith(("rd", "PTR")):
            v = m[2]
            w = re.fullmatch(rf" *(if|while|return|\}} while)? ?(\(?!?){v}\b(.*)", lines[i + 1])
            n = uses(lines, v) - sum(uses([lines[k]], v) for k in decl(lines))
            if n == 2 and w and w[1] in ("if", "return") and lines[i + 1].startswith(m[1] + w[1]) and v not in m[3] and is_local(lines, v):
                lines[i:i + 2] = [re.sub(rf"(?<!\w){v}\b", lambda _: m[3], lines[i + 1], count=1)]
                continue
            w = re.fullmatch(rf" *([AB]_\w{{4}}(\[\w+\])?) = {v};", lines[i + 1])
            if n == 2 and w and v not in m[3] and is_local(lines, v):
                lines[i:i + 2] = [f"{m[1]}{w[1]} = {m[3]};"]
                continue
        i += 1
    return lines


def is_local(lines, v):
    return any(re.search(rf"[ ,]{v}[,;]", lines[k]) for k in decl(lines))


def prune(lines):
    """locals nobody uses any more"""
    out = []
    ds = decl(lines)
    for i, l in enumerate(lines):
        if i in ds:
            m = re.fullmatch(r"    (\w+) (.*);", l)
            keep = [v for v in m[2].split(", ") if uses([q for k, q in enumerate(lines) if k not in ds], v)]
            if not keep:
                continue
            l = f"    {m[1]} {', '.join(keep)};"
        out.append(l)
    if ds and not decl(out) and len(out) > 2 and out[2] == "":
        del out[2]
    return out


def shorter(lines):
    """a_4, a_7 -> a, a2"""
    head = lines[0]
    taken = set(re.findall(r"\w+", head))
    ren = {}
    count = Counter()
    for k in decl(lines):
        for v in re.fullmatch(r"    \w+ (.*);", lines[k])[1].split(", "):
            m = re.fullmatch(r"([a-z]+)(_?\d+)?", v)
            if not m or v == "regs":
                continue
            while True:
                count[m[1]] += 1
                new = m[1] if count[m[1]] == 1 else f"{m[1]}{count[m[1]]}"
                if new not in taken:
                    break
            taken.add(new)
            ren[v] = new
    if not ren:
        return lines
    pat = re.compile(r"(?<![\w.])(" + "|".join(map(re.escape, sorted(ren, key=len, reverse=True))) + r")\b")
    return [lines[0]] + [pat.sub(lambda m: ren[m[1]], l) for l in lines[1:]]


def wrap(items, pad, first):
    out, line = [], pad + first
    for q in items:
        if len(line) + len(q) + 2 > 116 and line.strip() != first.strip():
            out.append(line.rstrip())
            line = pad + "   "
        line += q + ", "
    out.append(line.rstrip(", ") + " */")
    return out


ENTRIES = {}         # bank $69's table of jumps: address -> the function it leads to


def entries(fs):
    for f in fs:
        if f.bank == 0x69 and f.pc < 0x4100 and len(f.ins) == 1:
            ts = {g for v in f.calls.values() for g in v}
            if len(ts) == 1:
                ENTRIES[f.pc] = next(iter(ts))


def table_notes(lines, f):
    """the routines a table has, beside the call through it"""
    found = {}
    for p in f.places[:1]:
        for site, t in f.raw[p]["targets"].items():
            if t.get("table") and site in f.targets:
                at = {}
                for g in f.targets[site]:
                    for q in g.places:
                        at[q[0]] = g
                    for h in getattr(g, "past", ()):
                        for q in h.places:
                            at[q[0]] = g
                found[t["table"]] = [("f_" + (at.get(pc) or ENTRIES[pc]).id if pc in at or pc in ENTRIES else f"{pc:04X}") for pc in t["to"]]
    out = []
    for l in lines:
        m = re.search(r"nth\((0x[0-9A-F]{4}), ", l)
        if m and int(m[1], 16) in found:
            names = found[int(m[1], 16)]
            while names and re.fullmatch(r"[0-9A-F]{4}", names[-1]):
                names = names[:-1]
            out += wrap([f"{k} {q}" for k, q in enumerate(names)], l[:len(l) - len(l.lstrip())], "/* ")
        out.append(l)
    return out


def polish(c, f, names, fn):
    lines = [slots(l) for l in c.split("\n")]
    lines = [re.sub(r"0x000([1-9A-F]) \+ (PTR\(B_\w+\))(?=\))", lambda m: f"{m[2]} + {int(m[1], 16)}" if int(m[1], 16) > 1 else m[0], l) for l in lines]
    for step in (even, calls, fold, tables, calls, results, plainer):
        lines = step(lines)
    lines = local_cells(lines, [a for a in scratch.CELLS if f.local & scratch.BIT[a]])
    lines = fold(lines)
    lines = [re.sub(r"0x0001 \+ (PTR\(B_\w+\))(?=\))", r"\1 + 1", l) for l in lines]
    lines = table_notes(lines, f)
    lines = prune(lines)
    while len(lines) > 3 and lines[-2] == "    return;":
        del lines[-2]
    lines = layout(shorter(prune(lines)))
    t = name_ram("\n".join(lines), names)
    t = re.sub(r"\bf_\w\w_\w{4}_\w{4}\b", lambda m: fn.shown(m[0]), t)
    t = re.sub(r"(obj\.speed_[xy]\[[^]]*\] = )0x([89A-F][0-9A-F]);", lambda m: f"{m[1]}{int(m[2], 16) - 256};", t)
    t = re.sub(r"\(&(\w+\.\w+)\)\[0\]", r"\1", t)
    hands = [w + ", ".join(scratch.named(b, names)) for w, b in (("takes ", f.takes), ("gives ", f.gives)) if b]
    return (f"/* {'; '.join(hands)} */\n" if hands else "") + t


# ---- which file ------------------------------------------------------------------------------------------

def object_routines(fs):
    """{function: [(set of stage code, its areas, kind)]}, from config/objects.tsv"""
    by, of = defaultdict(list), {f.id: f for f in fs}
    for r in (ROOT / "decomp/config/objects.tsv").read_text().split("\n"):
        if r and r[0] != "#":
            name, areas, kind, i = r.split("\t")[:4]
            by[of[i]].append((name, areas, kind))
    return by


def units(fs):
    """{function: file's name}: those of one object together, a stage's, what several stages share"""
    roots = object_routines(fs)
    stage = lambda f: f.id[:2] in ("70", "71")
    next_ = {f: {g for ts in [*f.calls.values(), *f.targets.values()] for g in ts} for f in fs}
    reach = defaultdict(set)
    for r in roots:
        if not stage(r):
            continue
        todo, seen = [r], {r}
        while todo:
            f = todo.pop()
            reach[f].add(r)
            for g in next_[f]:
                if stage(g) and g not in seen and g not in roots:
                    seen.add(g)
                    todo.append(g)
    out = {}
    for f in fs:
        if not stage(f):
            continue
        rs = reach[f]
        sets = {t for r in rs for t, *_ in roots[r]}
        if len(rs) == 1:
            r = next(iter(rs))
            out[f] = (f"{next(iter(sets))}_{r.id[3:]}" if len(sets) == 1 else f"shared_{r.id[3:]}")
        else:
            out[f] = f"{next(iter(sets))}_common" if len(sets) == 1 else "shared_common" if rs else "loop"
    return out, roots


def main():
    write_ram_h()
    if "--ram" in sys.argv:
        return
    fs, names, ram = scratch.solve(program()), Names(), ram_names()
    where, roots = units(fs)
    entries(fs)
    DRAFT.mkdir(parents=True, exist_ok=True)
    for old in DRAFT.glob("*.c"):
        old.unlink()
    text, found = defaultdict(list), set()
    lines_was = lines_now = 0
    for n, c, why in everything(fs):
        f = fs[n]
        if names.function(f) in names.by_hand and "--all" not in sys.argv or c is None:
            continue
        c = for_wide(f, c, found)
        lines_was += c.count("\n") + 1
        c = polish(c, f, ram, names)
        lines_now += c.count("\n") + 1
        text[where.get(f, f"bank_{f.id[:2]}")].append((f.pc, f, c))
    for u, rows in text.items():
        rows.sort(key=lambda r: (r[0], r[1].id))
        parts, size = [[]], 0
        for r in rows:                    # a bank's in files of 1,000 lines
            if size > 1000 and (u.startswith("bank") or u.endswith(("common", "loop"))):
                parts.append([])
                size = 0
            parts[-1].append(r)
            size += r[2].count("\n") + 2
        for k, part in enumerate(parts):
            name = u if len(parts) == 1 else f"{u}_{k + 1}"
            head = ['#include "objects.h"', ""]
            r = next((r for r in roots if u.endswith("_" + r.id[3:]) and where[r] == u), None)
            if r:
                kinds = defaultdict(list)
                for t, areas, k in roots[r]:
                    kinds[f"{t} (areas {areas})"].append(k)
                head.insert(0, f"/* f_{r.id}: " + "; ".join(f"{t} kind {', '.join(k)}" for t, k in kinds.items()) + " */")
            body = "\n\n".join(q[2] for q in part) + "\n"
            head[-1:] = [f"#ifndef call_at_{q}\n{call_form(q)}\n#endif" for q in sorted(set(re.findall(r"\bcall_at_(\w+)\(", body)))] + [""]
            (DRAFT / f"{name}.c").write_text("\n".join(head) + "\n" + body, newline="\n")
    (DRAFT / "finished.txt").write_text("\n".join(str(p.relative_to(ROOT)).replace("\\", "/") for p in sorted((ROOT / "decomp/src").rglob("*.c"))), newline="\n")
    names.write_header(LIFTED / "names.h")
    print(sum(map(len, text.values())), "functions in", len(list(DRAFT.glob("*.c"))), "drafts;", lines_was, "lines are", lines_now)


if __name__ == "__main__":
    main()
