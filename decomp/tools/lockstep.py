"""Builds lockstep.c with the C that lift.py wrote and plays every recorded part in it, original and C side by side.

    python decomp/tools/lockstep.py <game.cue> [--auto] [--times] [--only NAME] [--key FILE or boot] [--frames N]

By default the parts of the recorded run (key to key); --auto: every stage step by itself. --times: also how long the original takes, for times.py. JOBS at a time (10)."""
import os
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

from check import JOBS, WORK, build

INPUT = WORK / "ref/rob/tests/rondo/runs/richter/input"
NAMES = ["RAM", "video RAM", "palette", "video registers", "sprites", "code RAM", "picture", "sample RAM"]


def main():
    args = sys.argv[1:]
    opt = lambda n, d=None: args[args.index(n) + 1] if n in args else d
    cue, trace = args[0], WORK / "trace"
    build(tool="lockstep")
    exe = str(WORK / "bin/lockstep.exe")
    keys = sorted(trace.glob("key_*.bin"))
    starts = [int.from_bytes(k.open("rb").read(4), "little") for k in keys]
    jobs = []
    if "--auto" in args:
        for who in "rm":
            for step in sorted({p.name[3:] for p in trace.glob("a1?*")}):
                jobs.append((f"{who}{step}", [exe, cue, str(trace / "key_02.bin"), "--auto", step, "7", opt("--frames", "2400")] + (["maria"] if who == "m" else [])))
    else:
        for k, key in enumerate(keys):
            n = opt("--frames") or (str(int((starts[k + 1] - starts[k]) * 1.4)) if k + 1 < len(keys) else None)
            jobs.append((key.stem, [exe, cue, str(key), "--input", str(INPUT)] + ([n] if n else [])))
    if opt("--key"):
        jobs = [("key", [exe, cue, opt("--key"), "--input", str(INPUT)] + ([opt("--frames")] if opt("--frames") else []))]
    jobs = [j for j in jobs if opt("--only") in (None, j[0])]
    (WORK / "lockstep").mkdir(exist_ok=True)
    env, times = {**os.environ, **({"TIMES": "1"} if "--times" in args else {})}, []

    def one(j):
        r = subprocess.run(j[1], capture_output=True, text=True, errors="replace", env=env)
        (WORK / "lockstep" / f"{j[0]}.txt").write_text(r.stdout + r.stderr)
        return j[0], r
    total, what = Counter(), Counter()
    with ThreadPoolExecutor(int(os.environ.get("JOBS", JOBS))) as pool:
        for name, r in pool.map(one, jobs):
            lines = r.stdout.strip().split("\n")
            times += [q.split("\t")[1:] for q in lines if q.startswith("TIME\t")]
            t = lines[-1].split("\t") if lines[-1].startswith("TOTAL") else None
            if not t:
                print(f"{name}: ended early, {r.returncode & 0xFFFFFFFF:08X}: {lines[-1][:150]}")
                total["ended early"] += 1
                continue
            for n, v in zip(["frames", "compared", "same", "out of step", "calls in C", "instructions left"], t[1:7]):
                total[n] += int(v)
            for n, v in zip(NAMES, t[7:]):
                what[n] += int(v)
            if t[2] != t[3] or t[4] != "0":
                print(f"{name}: {t[3]} of {t[2]} frames the same; {next((q for q in lines if q[:5] == 'frame'), '')[:230]}")
    print(", ".join(f"{v} {n}" for n, v in total.items()))
    print("different:", dict(+what))
    if "--times" in args:
        from times import write_sums
        write_sums("times_auto.txt" if "--auto" in args else "times_run.txt", times)


if __name__ == "__main__":
    main()
