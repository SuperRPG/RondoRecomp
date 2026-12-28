"""Steps that take draft.py's text of a function closer to what a person would write; none changes what it does. Each takes its lines
and gives them back. The work RAM is still A_xxxx[i] and B_xxxx here."""
import re

NUM = r"(?:0x[0-9A-F]+|\d+)"
CELL = r"(?:A_\w{4}\[\w+(?: \+ \w+)?\]|B_\w{4})"
PAD = lambda l: l[:len(l) - len(l.lstrip())]
PLACE = {"A_2BC8": ("A_2B70", "x"), "A_2CD0": ("A_2C78", "y")}
SPEED = {"A_2DD8": ("A_2D80", "speed_x"), "A_2E88": ("A_2E30", "speed_y")}
SIMPLE = r"(?:return\b[^{}]*|goto \w+|break|continue)"


def value(s):
    return int(s, 0)


def count(lines, v):
    return sum(len(re.findall(rf"(?<![\w.]){v}\b", l)) for l in lines)


def declared(lines):
    """{local: its type}"""
    out = {}
    for l in lines[1:]:
        if m := re.fullmatch(r"    (u8|u16|int|bool|Regs) ([\w, ]+);", l):
            for v in m[2].split(", "):
                out[v] = m[1]
    return out


def body(lines):
    return [l for l in lines[1:] if not re.fullmatch(r"    (u8|u16|int|bool|Regs) [\w, ]+;", l)]


def assigned(lines, v):
    return sum(bool(re.match(rf" *{v} (?:[-+|&^]|<<|>>)?= |.*(?:\+\+|--){v}\b|.*(?<![\w.]){v}(?:\+\+|--)|.*&{v}\b", l)) for l in lines)


def offsets(lines):
    """x2 = x + 1; ... x3 = x2 - 1  ->  x again; and a2 = a - 1 that is only compared  ->  a compared"""
    lines = list(lines)
    local = declared(lines)
    params = re.findall(r"u8 (\w+)(?=[,)])", lines[0])
    fixed = lambda v: v in params and not assigned(lines[1:], v) or v in local and assigned(lines[1:], v) == 1
    changed = True
    while changed:
        changed = False
        for i, l in enumerate(lines):
            m = re.fullmatch(rf" *(\w+) = (\w+) ([-+]) ({NUM});", l)
            if not m or m[1] not in local or not fixed(m[1]) or not fixed(m[2]):
                continue
            v, w, k = m[1], m[2], value(m[4]) * (1 if m[3] == "+" else -1)
            back = next((q for q in lines[:i] if (r := re.fullmatch(rf" *{w} = (\w+) ([-+]) ({NUM});", q)) and value(r[3]) * (1 if r[2] == "+" else -1) == -k), None)
            if back and w in local and back.strip().split(" ")[2] in params:
                u = back.strip().split(" ")[2]
                del lines[i]
                lines = [re.sub(rf"(?<![\w.]){v}\b", u, q) if not re.fullmatch(r"    (u8|u16|int|bool|Regs) [\w, ]+;", q) else q for q in lines]
                changed = True
                break
            rest = [q for q in body(lines) if q is not l and count([q], v)]
            forms = [re.findall(rf"(?<![\w.]){v}\b(?: (?:==|!=) {NUM}(?= *[)&|;]))?", q) for q in rest]
            if m[3] == "-" and rest and all(f != v for q in forms for f in q) and not any(re.search(rf"\({v}\b[^=!]*[&|]", q) and not re.search(rf"{v} [!=]= {NUM}", q) for q in rest):
                lines = [re.sub(rf"(?<![\w.]){v} (==|!=) ({NUM})", lambda r: f"{w} {r[1]} {(value(r[2]) - k) & 255}", q) for q in lines]
                lines.remove(next(q for q in lines if q == l))
                changed = True
                break
    return lines


def step_and_ask(lines):
    """L--; if (L != 0)  ->  if (--L != 0)"""
    out, i = [], 0
    while i < len(lines):
        m = re.fullmatch(rf"( *)({CELL}|\w+)(\+\+|--);", lines[i])
        if m and i + 1 < len(lines):
            c = re.escape(m[2])
            w = re.fullmatch(rf"{m[1]}if \({c}((?: (?:==|!=|<|>=|>|<=) [^&|]*)?\)(?: .*)?)", lines[i + 1])
            if w and not re.search(rf"(?<![\w.]){c}(?!\w)", w[1]):
                out.append(f"{m[1]}if ({m[3]}{m[2]}{w[1]}")
                i += 2
                continue
        out.append(lines[i])
        i += 1
    return out


def words(lines):
    """an object's place or speed in two bytes, taken from one and given to the same or another"""
    lines = list(lines)
    i = 0
    while i + 2 < len(lines):
        p = PAD(lines[i])
        a, b, c = lines[i:i + 3]
        if not (PAD(b) == PAD(c) == p):
            i += 1
            continue
        new = None
        m = re.fullmatch(rf" *(\w+) = (A_\w{{4}})\[([\w +]+)\]( \+ .*)?;", a)
        t = {**PLACE, **SPEED}.get(m[2]) if m else None
        if t and m[1] in declared(lines):
            hi, what = t
            v, lo, s = m[1], m[2], m[3]
            at = {"x": "AT_X", "y": "AT_Y"}.get(what)
            if m[4]:                       # t = low + E; low' = t; high' = high + (t >> 8)
                e = m[4][3:]
                w = re.fullmatch(rf" *{lo}\[([\w +]+)\] = {v};", b)
                q = w and (re.fullmatch(rf" *{hi}\[{re.escape(w[1])}\] = {hi}\[{re.escape(s)}\](?: \+ ({NUM}))? \+ \({v} >> 8\);", c)
                           or s == w[1] and re.fullmatch(rf" *{hi}\[{re.escape(s)}\] \+= {v} >> 8()?;", c))
                if q and count(body(lines), v) == 3 and not re.search(r"[&|^<>?]", re.sub(r"\(.*\)|\[[^]]*\]", "", e)):
                    k = q[1]
                    if k and not re.fullmatch(NUM, e):
                        q = None
                    else:
                        add = value(e) + (value(k) << 8 if k else 0) if re.fullmatch(NUM, e) else None
                        if add is not None and add >= 0x8000:
                            add -= 0x10000
                        text = e if add is None else (f"0x{add:04X}" if what.startswith("speed") else str(add)) if add >= 0 else (f"-0x{-add:04X}" if what.startswith("speed") else str(add))
                        if s == w[1]:
                            new = f"{p}add_{what}({s}, {text});"
                        elif at:
                            new = f"{p}set_{what}({w[1]}, {at}({s}) + {text});" if not text.startswith("-") else f"{p}set_{what}({w[1]}, {at}({s}) - {text[1:]});"
            else:                          # v = low; low' = v - K; high' = high - (v < K)
                w = re.fullmatch(rf" *{lo}\[([\w +]+)\] = {v} - (.*);", b)
                q = w and (re.fullmatch(rf" *{hi}\[{re.escape(w[1])}\] = {hi}\[{re.escape(s)}\] - \({v} < {re.escape(w[2])}\);", c)
                           or s == w[1] and re.fullmatch(rf" *{hi}\[{re.escape(s)}\] -= {v} < {re.escape(w[2])};", c))
                if q and count(body(lines), v) == 3 and not re.search(r"[-+&|^<>?]", re.sub(r"\(.*\)|\[[^]]*\]", "", w[2])):
                    if s == w[1]:
                        n = f"-0x{value(w[2]):04X}" if what.startswith("speed") and re.fullmatch(NUM, w[2]) else f"-{value(w[2])}" if re.fullmatch(NUM, w[2]) else f"-{w[2]}"
                        new = f"{p}add_{what}({s}, {n});"
                    elif at:
                        n = value(w[2]) if re.fullmatch(NUM, w[2]) else w[2]
                        new = f"{p}set_{what}({w[1]}, {at}({s}) - {n});"
        if new:
            lines[i:i + 3] = [new]
        i += 1
    return lines


def routines(lines):
    """calls through a table"""
    out = []
    used = count(body(lines), "regs")
    for l in lines:
        if m := re.fullmatch(r"( *)regs = (call_regs\(.*\));", l):
            if used == 1:
                l = f"{m[1]}{m[2]};"
        l = re.sub(r"^( *)call_regs\(go\(nth\((.*)\)\), \(Regs\)\{\.x = (\w+)\}\);$", r"\1run_nth(\2, \3);", l)
        l = re.sub(r"^( *)call_at_x\(go\(nth\((.*)\)\), (\w+)\);$", r"\1run_nth(\2, \3);", l)
        out.append(l)
    return out


def truths(lines):
    if not lines[0].startswith("bool "):
        return lines
    lines = [re.sub(r"\breturn 1;", "return true;", re.sub(r"\breturn 0;", "return false;", l)) for l in lines]
    out, i = [], 0
    while i < len(lines):
        m = re.fullmatch(r"( *)if \((.*)\) \{", lines[i])
        if m and i + 3 < len(lines) and lines[i + 2] == m[1] + "}":
            r, s = lines[i + 1].strip(), lines[i + 3]
            if r in ("return true;", "return false;") and s == m[1] + ("return false;" if r == "return true;" else "return true;"):
                c = m[2]
                if r == "return false;":
                    q = re.fullmatch(r"([^&|()]*(?:\([^()]*\))?[^&|()]*) (==|!=|<|>=|>|<=) ([\w\[\]]+)", c)
                    c = f"{q[1]} { {'==': '!=', '!=': '==', '<': '>=', '>=': '<', '>': '<=', '<=': '>'}[q[2]]} {q[3]}" if q else c[1:] if re.fullmatch(r"!\w+\([^()]*\)", c) else f"!({c})"
                out.append(f"{m[1]}return {c};")
                i += 4
                continue
        out.append(lines[i])
        i += 1
    return out


def block(lines, i):
    """the index of the } that closes the block opened in line i"""
    p = PAD(lines[i])
    return next((k for k in range(i + 1, len(lines)) if lines[k].startswith(p + "}")), None)


def switches(lines):
    """a = state; if (a == 0) {... return;} if (a == 1) {... return;} ...  ->  switch"""
    lines = list(lines)
    i = 0
    while i < len(lines):
        m = re.fullmatch(rf"( *)(\w+) = ({CELL});", lines[i])
        if not m or m[2] not in declared(lines) or assigned(lines[1:], m[2]) != 1:
            i += 1
            continue
        p, v, e = m[1], m[2], m[3]
        cases, k, other, seen = [], i + 1, None, 0
        while k < len(lines):
            q = re.fullmatch(rf"{p}if \({v} (==|!=) ({NUM})\) \{{", lines[k])
            end = q and block(lines, k)
            if not q or lines[end] != p + "}" or not re.fullmatch(rf"{p}    {SIMPLE};", lines[end - 1]):
                break
            seen += 1
            inside = lines[k + 1:end]
            k = end + 1
            if q[1] == "==":
                cases.append((q[2], inside))
            else:
                other = inside
                stop = next((j for j in range(k, len(lines)) if len(PAD(lines[j])) < len(p) and lines[j].strip() and not re.fullmatch(r"\w+:;", lines[j])), len(lines))
                cases.append((q[2], ["    " + l if not re.fullmatch(r"\w+:;", l) else l for l in lines[k:stop]]))
                k = stop
                break
        if len(cases) < 2 or count([l for c in cases for l in c[1]] + (other or []), v) or count(lines[k:], v) or p != "    " and other is not None:
            i += 1
            continue
        new = [f"{p}switch ({e}) {{"]
        for c, inside in cases:
            new += [f"{p}case {c}:", *inside]
            if inside and not re.fullmatch(rf" *{SIMPLE};", inside[-1]):
                new.append(f"{p}    return;")
        if other is not None:
            new += [f"{p}default:", *other]
        lines[i:k] = new + [p + "}"]
        i += len(new)
    return lines


def one_line(lines):
    """if (c) { return; }  ->  if (c) return;"""
    out, i = [], 0
    while i < len(lines):
        m = re.fullmatch(r"( *)if \((.*)\) \{", lines[i])
        if m and i + 2 < len(lines) and lines[i + 2] == m[1] + "}":
            s = lines[i + 1].strip()
            line = f"{m[1]}if ({m[2]}) {s}"
            if s.endswith(";") and not s.startswith(("if ", "for ", "while ", "do ", "/*")) and len(line) <= (118 if re.fullmatch(SIMPLE + ";", s) else 96):
                out.append(line)
                i += 3
                continue
        out.append(lines[i])
        i += 1
    return out


def first_use(lines):
    """locals declared where they first get their value"""
    lines = list(lines)
    labels = any(re.fullmatch(r"\w+:;", l) for l in lines)
    for v, kind in declared(lines).items():
        at = [i for i, l in enumerate(lines) if i and count([l], v) and not re.fullmatch(r"    (u8|u16|int|bool|Regs) [\w, ]+;", l)]
        if not at:
            continue
        i = at[0]
        m = re.fullmatch(rf"( *){v} = (.*);", lines[i])
        if not m or count([m[2]], v) or labels and m[1] != "    ":
            continue
        end = next((k for k in range(i + 1, len(lines)) if lines[k].strip() and len(PAD(lines[k])) < len(m[1]) and not re.fullmatch(r"\w+:;", lines[k])), len(lines))
        if at[-1] >= end or i and re.fullmatch(r" *(case .*|default):", lines[i - 1]):
            continue
        if labels and any(re.fullmatch(r"\w+:;", l) for l in lines[i:end]) and any("goto " in l for l in lines[:i]):
            continue                       # a jump past it
        lines[i] = f"{m[1]}{kind} {v} = {m[2]};"
        for k, l in enumerate(lines[1:], 1):
            if (q := re.fullmatch(r"    (u8|u16|int|bool|Regs) ([\w, ]+);", l)) and v in q[2].split(", "):
                rest = [w for w in q[2].split(", ") if w != v]
                if rest:
                    lines[k] = f"    {q[1]} {', '.join(rest)};"
                else:
                    del lines[k]
                    if k < len(lines) and lines[k] == "" and lines[k - 1] == "{":
                        del lines[k]
                break
    return lines


def local_cells(lines, cells):
    """scratch bytes that are only the function's own become variables: m2; two that make an address: p0"""
    text = "\n".join(lines[1:])
    new = {"u16": [], "u8": []}
    done = set()
    for a in cells:
        if a + 1 in cells and f"B_{a:04X}" in text and a not in done:
            rest = re.sub(rf"\bPTR\(B_{a:04X}\)|\bSET16\(B_{a:04X}, ", "", text)
            if not re.search(rf"\bB_({a:04X}|{a + 1:04X})\b", rest):
                p = f"p{a & 0xFF:X}".lower()
                out = []
                for l in text.split("\n"):
                    if m := re.fullmatch(rf"( *)SET16\(B_{a:04X}, (.*)\);", l):
                        l = f"{m[1]}{p} = {m[2]};"
                    out.append(l)
                text = re.sub(rf"\bPTR\(B_{a:04X}\)", p, "\n".join(out))
                if f"SET16(B_{a:04X}" in text:
                    raise ValueError("SET16 in the middle of a line")
                new["u16"].append(p)
                done |= {a, a + 1}
    for a in cells:
        if a in done or not re.search(rf"\bB_{a:04X}\b", text):
            continue
        if re.search(rf"\b(?:PTR|SET16)\(B_({a:04X}|{a - 1:04X})\b", text):
            continue                       # half of an address that is put together by bytes
        v = f"m{a & 0xFF:X}".lower()
        text = re.sub(rf"\bB_{a:04X}\b", v, text)
        new["u8"].append(v)
    decls = [f"    {t} {', '.join(vs)};" for t, vs in new.items() if vs]
    if not decls:
        return lines
    out = [lines[0], *text.split("\n")]
    at = 2 if out[1] == "{" else 1
    old = re.fullmatch(r"    (u8|u16|int|bool|Regs) [\w, ]+;", out[at])
    return out[:at] + decls + ([] if old else [""]) + out[at:]


def negatives(lines):
    """(v ^ 0xFF) + 1 is -v in a byte"""
    kinds = declared(lines)
    one = r"[\w.]+(?:\[[^][]*\])?"
    out = []
    for l in lines:
        if (m := re.fullmatch(rf"( *)({one}) = \(({one}) \^ 0xFF\) \+ 1;", l)) and kinds.get(m[2], "u8") == "u8":
            l = f"{m[1]}{m[2]} = -{m[3]};"
        out.append(l)
    return out


def plainer(lines):
    for step in (offsets, step_and_ask, words, negatives, routines, truths):
        lines = step(lines)
    return lines


def layout(lines):
    for step in (switches, one_line, first_use):
        lines = step(lines)
    return lines
