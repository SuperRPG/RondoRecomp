"""Builds the functions' C with the checker, runs it over all trace parts and sums up what it found.

    python decomp/tools/check.py <game.cue> [--only FUNCTION] [--part NAME] [--show N] [--quick N] [--build] [--learn]
    python decomp/tools/check.py <game.cue> --why FUNCTION...
    python decomp/tools/check.py <game.cue> --mine FILE.c... [--show N]

--drafts: with the drafts (draft.py) of what isn't in decomp/src yet, in place of lift.py's plain C.
--mine: only what these files of decomp/src define, with the drafts (draft.py) for all else: in the recorded states, and in ones that
are made up. What fails there in the draft too isn't told: states can be made up that the game never has. (draft.py --all comes first.)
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
from tracedata import ROOT, WORK, parts, patiently, put  # noqa: E402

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


COMMON = ["-O1", "-w", "-DCHECK", "-DPCE_FB_MAX_W=512", "-Iruntime", "-Ithird_party/lzma", "-Idecomp/include", f"-I{LIFTED}", "-I" + str(WORK / "gen")]


def compile_all(todo, flags=()):
    """[(source, object)]; what doesn't compile is told"""
    def one(q):
        q[1].parent.mkdir(parents=True, exist_ok=True)
        tmp = q[1].with_suffix(f".{os.getpid()}.tmp")
        r = subprocess.run([CC, *COMMON, *flags, "-c", str(q[0]), "-o", str(tmp)], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
        if r.returncode == 0:
            os.replace(tmp, q[1])
        return q[0], r.returncode, r.stderr
    with ThreadPoolExecutor(JOBS) as pool:
        bad = [r for r in pool.map(one, todo) if r[1]]
    for f, _, err in bad[:6]:
        lines = err.split("\n")
        print(f, "doesn't compile:")
        for k, e in enumerate(lines):
            if "error" in e:
                print("\n".join(lines[k:k + 3])[:600])
    if bad:
        sys.exit(1)


FUNCTION = re.compile(r"^(?:[a-z]\w* )+\*?(\w+)\([^;{}]*\)\n\{.*?^\}\n", re.S | re.M)


def defined(path, names):
    from lift import DEFINED
    return {names.symbol(n) for n in DEFINED.findall(Path(path).read_text(encoding="utf-8"))}


def build_mine(mine):
    """(checker with these files, checker with the drafts alone, the functions of these files)"""
    from lift import Names
    names = Names()
    names.write_header(LIFTED / "names.h")
    old = lambda f, o: not o.exists() or o.stat().st_mtime < f.stat().st_mtime
    finished = [ROOT / p for p in (WORK / "draft/finished.txt").read_text().split()]      # (the drafts are of what isn't in these)
    finished = [p for p in finished if p.exists() and p.name != "runtime.c" and p not in mine]
    base = [(ROOT / r, WORK / "obj_draft/base" / (Path(r).stem + ".o")) for r in RUNTIME + ["decomp/tools/check.c"]]
    base += [(LIFTED / "glue.c", WORK / "obj_draft/base/glue.o")]
    done = [(p, WORK / "obj_draft/src" / ("_".join(p.relative_to(ROOT / "decomp/src").parts)[:-2] + ".o")) for p in finished]
    drafts = [(p, WORK / "obj_draft" / (p.stem + ".o")) for p in sorted((WORK / "draft").glob("*.c"))]
    header = max((ROOT / "decomp/include" / h).stat().st_mtime for h in ("game.h", "view.h", "port.h"))
    todo = [(f, o) for f, o in base + done + drafts if old(f, o) or (f.name == "check.c" and o.stat().st_mtime < header)]
    compile_all(todo)
    has = {}
    for f, o in drafts:
        has[o] = defined(f, names)
    in_src = set().union(*(defined(p, names) for p in finished)) if finished else set()
    def link(exe, extra, own):
        there = in_src | own
        keep, rest = [o for _, o in base + done] + extra, []
        for f, o in drafts:
            if not has[o] & there:
                keep.append(o)
            elif has[o] - there:              # some of a draft's: what is left of it
                part = WORK / "obj_mine" / f"{exe.stem}__{f.name}"
                put(part, FUNCTION.sub(lambda m: "" if names.symbol(m[1]) in there else m[0], f.read_text(encoding="utf-8")))
                rest.append((part, part.with_suffix(".o")))
        compile_all(rest)
        keep += [o for _, o in rest]
        rsp = exe.with_suffix(".rsp")
        rsp.write_text("\n".join(str(o).replace("\\", "/") for o in keep))
        r = subprocess.run([CC, "@" + str(rsp), "-o", str(exe)], cwd=ROOT, capture_output=True, text=True)
        if r.returncode:
            print("doesn't link:\n", r.stderr[:3000])
            sys.exit(1)
    plain = WORK / "bin" / "draft.exe"
    if todo or not plain.exists() or in_src & set().union(*has.values()):
        new = plain.with_name(f"draft_{os.getpid()}.exe")
        link(new, [], set())
        try:
            patiently(lambda: os.replace(new, plain))
        except PermissionError:                   # another check is running the old one: that will do for them
            plain = new
    if not mine:
        return plain
    tag = "_".join(mine[0].relative_to(ROOT / "decomp/src").parts)[:-2]
    objs = [WORK / "obj_mine" / ("_".join(p.relative_to(ROOT / "decomp/src").parts)[:-2] + ".o") for p in mine]
    compile_all(list(zip(mine, objs)))
    own = set().union(*(defined(p, names) for p in mine))
    ids = {q[:-1] if q.endswith(",") else q for q in own if q.startswith("f_")}
    exe = WORK / "bin" / f"mine_{tag}.exe"
    link(exe, objs, own)
    return exe, plain, sorted(ids), names


def check_mine(cue, files, show):
    exe, plain, own, names = build_mine([Path(f).resolve() for f in files])
    only, some = ",".join(own), [",".join(own[k:k + 400]) for k in range(0, len(own), 400)]        # (check.c makes up states for 512)
    if len(own) > 200:                    # too long for a command
        for k, text in enumerate([only, *some]):
            put(WORK / f"obj_mine/only{k}.txt", text)
        only, *some = [f"@{WORK / f'obj_mine/only{k}.txt'}" for k in range(len(some) + 1)]
    want = sorted(parts(), key=lambda p: -(p / "states.idx").stat().st_size)
    tried, failed, note, made, was = Counter(), Counter(), {}, Counter(), set()
    jobs = [(cue, p, only, 12, exe, None) for p in want] + [(cue, p, q, 0, e, "8") for p in want for q in some for e in (exe, plain)]
    with ThreadPoolExecutor(JOBS) as pool:
        got = list(pool.map(run_part, jobs))
    bad = {}
    for (_, p, _, _, e, up), (part, text) in zip(jobs, got):
        for line in text.split("\n"):
            q = line.split("\t")
            if q[0] == "HANG" or len(q) == 5:
                name = q[1] if q[0] == "HANG" else q[0]
                wrong = q[0] == "HANG" or int(q[2])
                if e == plain:
                    was |= {(name, p.name)} if wrong else set()
                    continue
                if q[0] != "HANG":
                    (made if up else tried)[name] += int(q[1]) - int(q[3])
                if wrong:
                    bad.setdefault(name, []).append((bool(up), p.name, "hangs or crashes" if q[0] == "HANG" else q[4]))
    wrong = {n: [r for r in rs if not (r[0] and (n, r[1]) in was)] for n, rs in bad.items()}
    wrong = {n: rs for n, rs in wrong.items() if rs}
    print(f"{len(own)} functions: {len(wrong)} wrong, {sum(1 for n in own if n not in wrong and tried[n])} right in recorded states, "
          f"{sum(1 for n in own if n not in wrong and not tried[n] and made[n])} only in made-up ones, {sum(1 for n in own if n not in wrong and not tried[n] and not made[n])} not tested")
    for n, rs in list(wrong.items())[:show]:
        up, part, what = rs[0]
        print(f"  {names.shown(n)}: {'made up, ' if up else ''}{part}: {what}")
    none = [names.shown(n) for n in own if n not in wrong and not tried[n] and not made[n]]
    if none:
        print("  not tested:", ", ".join(none))


def run_part(q):
    cue, part, only, quick = q[:4]
    exe, up = q[4:] if len(q) > 4 else (EXE, None)
    env = {**os.environ, "MADE_UP": up} if up else None
    out, first, hung = "", 0, []
    while True:
        r = subprocess.run([str(exe), cue, str(part), str(first), only or "", str(quick), *hung], stdout=subprocess.PIPE,
                           stderr=subprocess.DEVNULL, text=True, errors="replace", env=env)
        out += r.stdout
        if r.returncode == 3 and "HANG" in r.stdout:
            last = r.stdout.strip().split("\n")[-1].split("\t")
            first = int(last[2]) + 1
            hung.append(last[1])
            continue
        if r.returncode:
            out += f"ENDED\t{part.name}\t{r.returncode & 0xFFFFFFFF:08X}\n"
        break
    if exe == EXE:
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
    if "--mine" in args:
        files = [a for a in args[args.index("--mine") + 1:] if a.endswith(".c")]
        return check_mine(args[0], files, int(opt("--show") or 25))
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
    if "--drafts" in args:                # all of them with the drafts in place of what isn't written yet
        global EXE
        build_mine([])
        EXE, n = WORK / "bin" / "draft.exe", 0
    else:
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
