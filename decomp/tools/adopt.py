"""Starts a source file from drafts: puts them together there, with the names functions and RAM have by now.

    python decomp/tools/adopt.py decomp/src/enemies/bat.c DRAFT...          whole drafts (draft.py's files, without .c)
    python decomp/tools/adopt.py decomp/src/enemies/bat.c --functions NAME...   or single functions, out of any of them

It doesn't touch a file that is there already. Then: read it, name what is in it (name.py), say what it does, make it plain."""
import re
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from draft import DRAFT, name_ram, ram_names  # noqa: E402
from lift import Names  # noqa: E402

FUNCTION = re.compile(r"^(?:[a-z]\w* )+\*?(\w+)\([^;{}]*\)\n\{.*?^\}\n", re.S | re.M)


def up_to_date(text, names, ram):
    # a draft made before a name was given has the id, or the name before
    text = re.sub(r"\bf_(\w\w_\w{4}_\w{4})\b", lambda m: names.fn.get(m[1], m[0]), text)
    return name_ram(text, ram)


def main():
    to, *what = sys.argv[1:]
    to = Path(to)
    if to.exists():
        sys.exit(f"{to} is there already")
    names, ram = Names(), ram_names()
    if what[0] == "--functions":
        want = {"f_" + w if re.match(r"\w\w_\w{4}_", w) else names.symbol(w) for w in what[1:]}
        out = []
        for p in sorted(DRAFT.glob("*.c")):
            out += [m[0] for m in FUNCTION.finditer(p.read_text(encoding="utf-8")) if names.symbol(m[1]) in want]
        body = "\n".join(out)
    else:
        parts = [(DRAFT / f"{w.removesuffix('.c')}.c").read_text(encoding="utf-8") for w in what]
        body = "\n".join(p.replace('#include "objects.h"\n', "") for p in parts)
    to.parent.mkdir(parents=True, exist_ok=True)
    text = '#include "objects.h"\n\n' + up_to_date(body, names, ram).strip() + "\n"
    to.write_text(re.sub(r"\n{3,}", "\n\n", text), encoding="utf-8", newline="\n")
    print(to, text.count("\n"), "lines,", len(FUNCTION.findall(text)), "functions")


if __name__ == "__main__":
    main()
