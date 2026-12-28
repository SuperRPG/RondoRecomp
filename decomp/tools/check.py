"""Builds the functions' C with the checker, runs it over all trace parts and sums up what it found.

    python decomp/tools/check.py <game.cue> [--only FUNCTION] [--part NAME] [--show N] [--quick N] [--build] [--learn]
    python decomp/tools/check.py <game.cue> --why FUNCTION...

--quick N: only N states of a function in each part. --times: time.tsv gets how long the original's functions took. --learn: registers.tsv gets what was found out about registers (program.py's
registers()); program.py and lift.py --write come next, and then another check. JOBS at a time (10). Results: work/decomp/check/<part>.txt, all together in work/decomp/check.tsv."""
import os
import re
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent)]
from tracedata import ROOT, WORK, parts  # noqa: E402

JOBS = int(os.environ.get("JOBS", 10))
CC = os.environ.get("CC", "clang")
LIFTED = WORK / "gen" / "lifted"
EXE = WORK / "bin" / "check.exe"
RUNTIME = """runtime/cpu/huc6280.c runtime/cpu/huc6280_info.c runtime/pce/pce.c runtime/pce/video.c runtime/pce/disc.c runtime/pce/chd.c
    runtime/pce/discid.c runtime/pce/bios_hle.c runtime/pce/kanji_font.c runtime/pce/bram.c runtime/pce/sound.c runtime/pce/state.c
    runtime/recomp/dispatch.c runtime/recomp/recomp_none.c runtime/util/png.c third_party/lzma/LzmaDec.c decomp/src/runtime.c""".split()


def build(why=False, tool="check"):
    """the checker; `why`: with every entry recorded, for --why. Or another tool, with the C as the port runs it"""
    wide = tool == "tour"
    obj = WORK / ("obj_why" if why else "obj" if tool == "check" else "obj_wide" if wide else "obj_port")
    obj.mkdir(exist_ok=True)
    exe = WORK / "bin" / ("why.exe" if why else f"{tool}.exe")
    flags = ["-O1", "-w", "-Iruntime", "-Ithird_party/lzma", "-Idecomp/include", f"-I{LIFTED}", "-I" + str(WORK / "gen")]
    flags += ["-DCHECK"] if tool == "check" else []
    flags += ["-Itools/frontend"] if wide else ["-DPCE_FB_MAX_W=512"]      # (as the recorded states have it)
    flags += ["-DWHY"] if why else []
    newest = lambda *fs: max(Path(f).stat().st_mtime for f in fs)
    game = newest(*(ROOT / "decomp/include").glob("*.h"), *(ROOT / "tools/frontend").glob("[lw]*.h"), *(ROOT / "runtime").rglob("*.h"))
    todo, objs = [], []
    for f in [ROOT / r for r in RUNTIME + [f"decomp/tools/{tool}.c"] + (["tools/frontend/changes.c", "tools/frontend/level.c", "tools/frontend/widescreen.c"] if wide else [])] + sorted(LIFTED.glob("*.c")) + [p for p in sorted((ROOT / "decomp/src").rglob("*.c")) if p.name != "runtime.c"]:
        o = obj / (f.stem + ".o")
        objs.append(o)
        need = max(game, newest(f), newest(LIFTED / "lifted.h") if f.parent == LIFTED or "decomp" in f.parts else 0)
        if not o.exists() or o.stat().st_mtime < need:
            todo.append((f, o))

    def compile_one(q):
        r = subprocess.run([CC, *flags, *(["-finstrument-functions"] if why and (q[0].parent == LIFTED or "src" in q[0].parts and q[0].name != "runtime.c") else []), "-c", str(q[0]), "-o", str(q[1])], cwd=ROOT, capture_output=True, text=True)
        return q[0].name, r.returncode, r.stderr
    with ThreadPoolExecutor(JOBS) as pool:
        bad = [r for r in pool.map(compile_one, sorted(todo, key=lambda q: -q[0].stat().st_size)) if r[1]]
    for name, _, err in bad:
        print(name, "doesn't compile:\n", "\n".join(e for e in err.split("\n") if "error" in e)[:3000])
    if bad:
        sys.exit(1)
    if todo or not exe.exists():
        r = subprocess.run([CC, *map(str, objs), "-o", str(exe)], cwd=ROOT, capture_output=True, text=True)
        if r.returncode:
            print("doesn't link:\n", r.stderr[:3000])
            sys.exit(1)
    return len(todo)


def run_part(q):
    cue, part, only, quick = q
    out, first, hung = "", 0, []
    while True:
        r = subprocess.run([str(EXE), cue, str(part), str(first), only or "", str(quick), *hung], stdout=subprocess.PIPE,
                           stderr=subprocess.DEVNULL, text=True, errors="replace")
        out += r.stdout
        if r.returncode == 3 and "HANG" in r.stdout:
            last = r.stdout.strip().split("\n")[-1].split("\t")
            first = int(last[2]) + 1
            hung.append(last[1])
            continue
        if r.returncode:
            out += f"ENDED\t{part.name}\t{r.returncode & 0xFFFFFFFF:08X}\n"
        break
    (WORK / "check" / f"{part.name}.txt").write_text(out)
    return part.name, out


def learn(found):
    """adds to decomp/config/registers.tsv; found: (function's name, "changes", "wants" or "gives", register)"""
    from lift import Names
    from program import program, registers
    label = Names()
    ids = {label.function(f): f.id for f in program()}
    known = {(f, what, r) for (f, what), rs in registers().items() for r in rs}
    new = {(ids[f], what, r) for f, what, r in found} - known
    rows = {}
    for f, what, r in sorted(known | new):
        rows[f, what] = rows.get((f, what), "") + r
    path = ROOT / "decomp" / "config" / "registers.tsv"
    if new:
        path.parent.mkdir(exist_ok=True)
        path.write_text("# what check.py --learn found out about functions' registers; program.py's registers() reads it\n"
                        + "".join(f"{f}\t{what}\t{rs}\n" for (f, what), rs in sorted(rows.items())), newline="\n")
    print(len(new), "new facts about registers:", *(f"{f} {what} {r}" for f, what, r in sorted(new)[:12]))


def times(rows):
    """writes decomp/config/time.tsv from (name, cycles, accesses): a time for the call and one for each access, for functions that
    take a while and that lift.py's usual ones don't fit"""
    from lift import USUAL_TIME, Names
    from program import program
    label = Names()
    ids = {label.function(f): f.id for f in program()}
    base, per = (int(v) for v in USUAL_TIME.split(","))
    by, out = {}, []
    for name, took, n in rows:
        by.setdefault(name, []).append((took, n))
    off = lambda b, p, q: sum(abs(t - b - n * p / 16) for t, n in q)
    for name, q in sorted(by.items(), key=lambda r: ids[r[0]]):
        total = sum(t for t, n in q)
        if max(t for t, n in q) < 400 or off(base, per, q) < total * 0.15:
            continue
        # the line that is the least off, through the calls with the fewest and the most accesses' surroundings
        rates = sorted({min(65535, round(16 * t / n)) for t, n in q if n} | {0, per})
        best = None
        for p in rates[::max(1, len(rates) // 24)]:
            rest = sorted(t - n * p / 16 for t, n in q)
            b = min(65535, max(0, round(rest[len(rest) // 2])))
            if best is None or off(b, p, q) < best[0]:
                best = off(b, p, q), b, p
        out.append(f"{ids[name]}\t{best[1]}\t{best[2]}\n")
    (ROOT / "decomp/config/time.tsv").write_text("# how long the original's functions take (check.py --times): cycles a call, and 16ths of one for each access to memory by address\n" + "".join(out), newline="\n")
    print(len(out), "functions' times written")


def main():
    args = sys.argv[1:]
    opt = lambda n: args[args.index(n) + 1] if n in args else None
    if "--why" in args:                   # where the two ways part, for each of these functions
        build(True)
        rows = {r.split("\t")[0]: r.split("\t") for r in (WORK / "check.tsv").read_text().split("\n") if r}

        def why(m):
            part = rows[m][5].split(":")[0] if m in rows and rows[m][5] else opt("--part")
            if not part:
                return f"{m}: no failure is known"
            r = subprocess.run([str(WORK / "bin" / "why.exe"), args[0], str(WORK / "trace" / part), "0", m], stdout=subprocess.PIPE,
                               stderr=subprocess.DEVNULL, text=True, errors="replace")
            return r.stdout.strip()
        with ThreadPoolExecutor(JOBS) as pool:
            for text in pool.map(why, args[args.index("--why") + 1:]):
                print(text, "\n")
        return
    if "--times" in args:
        os.environ["TIMES"] = "1"
    n = build()
    if "--build" in args:
        print(n, "files compiled")
        return
    (WORK / "check").mkdir(exist_ok=True)
    want = [p for p in parts() if not opt("--part") or p.name == opt("--part")]
    want.sort(key=lambda p: -(p / "states.idx").stat().st_size)
    with ThreadPoolExecutor(JOBS) as pool:
        got = list(pool.map(run_part, [(args[0], p, opt("--only"), opt("--quick") or 0) for p in want]))
    tried, failed, stuck, hang, note, ended = Counter(), Counter(), Counter(), Counter(), {}, []
    unknown, learned, took = 0, set(), []
    for part, text in got:
        for line in text.split("\n"):
            q = line.split("\t")
            if q[0] == "TIME":
                took.append((q[1], int(q[2]), int(q[3])))
            elif q[0] == "HANG":
                hang[q[1]] += 1
                note.setdefault(q[1], f"{part}: hangs or crashes at state {q[2]}")
            elif q[0] == "ENDED":
                ended.append(q[1:])
            elif q[0] in ("CHANGES", "WANTS", "GIVES"):
                learned.add((q[1], q[0].lower(), q[2]))
            elif q[0].startswith("states at"):
                unknown += int(q[1])
            elif len(q) == 5:
                name = q[0]
                tried[name] += int(q[1])
                failed[name] += int(q[2])
                stuck[name] += int(q[3])
                if int(q[2]):
                    note.setdefault(name, f"{part}: {q[4]}")
    names = sorted((set(tried) | set(hang)) - {""})
    bad = [m for m in names if failed[m] or hang[m]]
    good = [m for m in names if m not in bad and tried[m] > stuck[m]]
    print(f"{len(good)} functions agree in all their {sum(tried[m] - stuck[m] for m in good)} states; {len(bad)} don't; "
          f"{sum(1 for m in names if tried[m] == stuck[m] and m not in hang)} never finish by themselves; {unknown} states at no known function")
    for e in ended:
        print("  ended early:", *e)
    kinds = Counter(re.sub(r"\$?[0-9A-F]{2,}", "#", note[m].split(": ", 2)[-1]) for m in bad)
    if kinds:
        print(kinds.most_common(14))
    (WORK / "check.tsv").write_text("".join(f"{m}\t{tried[m]}\t{failed[m]}\t{stuck[m]}\t{hang[m]}\t{note.get(m, '')}\n" for m in names))
    if "--learn" in args:
        learn(learned)
    if took:
        times(took)
    from lift import Names
    from program import program
    label = Names()
    fs = {label.function(f): f for f in program()}
    if not opt("--only") and not opt("--part"):
        rest = {m: f for m, f in fs.items() if m not in good and m not in bad}
        below = lambda f: {g for ts in [*f.calls.values(), *f.targets.values()] for g in ts}
        within = {g for m in good for g in below(fs[m])}
        ran = {m for m, f in rest.items() if f.ran}
        direct = {m for m in ran if fs[m] in within}
        print(f"never tested on their own: {len(rest)} of {len(fs)}; {len(ran)} of them ran in the recordings, {len(direct)} of those are called by tested ones")
        (WORK / "untested.tsv").write_text("".join(f"{m}\t{'called by tested' if m in direct else 'ran' if m in ran else 'never ran'}\n" for m in sorted(rest)))
    if bad:                               # those that call no other that is wrong come first: the causes
        wrong = {fs[m] for m in bad}
        below = lambda f: {g for ts in [*f.calls.values(), *f.targets.values()] for g in ts}
        first = [m for m in bad if not (below(fs[m]) - {fs[m]}) & wrong]
        print(len(first), "of them call only functions that agree:")
        bad = first + [m for m in bad if m not in first]
    for m in bad[:int(opt("--show") or 25)]:
        print(f"  {m}  {failed[m]}/{tried[m]}  {note[m]}")


if __name__ == "__main__":
    main()
