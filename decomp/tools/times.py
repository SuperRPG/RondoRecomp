"""Works out how long the original took for each function that the port runs in C, for the game to slow down where it
did (port.h: decomp_slows), and writes decomp/config/time.tsv: cycles a call, and for each time the C goes to memory.

    python decomp/tools/lockstep.py <game.cue> --times            what they took in the recorded run,
    python decomp/tools/lockstep.py <game.cue> --auto --times     in each stage,
    python decomp/tools/check.py <game.cue> --times               and in single recorded states, for what neither ran;
    python decomp/tools/times.py                                  then this, and lift.py --write and --port

The three leave sums in work/decomp/times_*.txt: function, calls, cycles, accesses, cycles * accesses, accesses^2, cycles^2."""
from collections import defaultdict

from lift import TIMES, USUAL_TIME, Names
from program import program
from tracedata import WORK

PLAY, ENOUGH = ("times_run.txt", "times_auto.txt"), 8


def write_sums(name, lines):
    """of TIME lines: function, then the six sums"""
    sums = defaultdict(lambda: [0.0] * 6)
    for q in lines:
        if q[0][0] == "-":                # (BETWEEN and SPLIT: for port.c)
            continue
        sums[q[0]] = [a + float(b) for a, b in zip(sums[q[0]], q[1:])]
    (WORK / name).write_text("".join(f + "".join(f"\t{v:.0f}" for v in s) + "\n" for f, s in sorted(sums.items())), newline="\n")
    print(len(sums), "functions' times in", WORK / name)


def read_sums(name):
    p = WORK / name
    return {q[0]: [float(v) for v in q[1:]] for q in (r.split("\t") for r in p.read_text().split("\n") if r)} if p.exists() else {}


def fit(s):
    """(cycles a call, 16ths of a cycle an access) that are the least off; long calls count the most: a frame is late because of those"""
    calls, t, n, tn, nn, tt = s
    whole = lambda v: min(65535, max(0, round(v)))
    base = lambda v: min(65535, max(-65535, round(v)))
    off = lambda b, p: tt - 2 * b * t - p / 8 * tn + calls * b * b + b * p / 8 * n + p * p / 256 * nn
    tries = [(t / calls, 0)]
    if nn:
        tries.append((0, 16 * tn / nn))
    if over := calls * nn - n * n:
        up = (calls * tn - t * n) / over
        tries.append(((t - up * n) / calls, 16 * up))
    return min((off(base(b), whole(p)), base(b), whole(p)) for b, p in tries)


def main():
    label = Names()
    ids = {label.function(f): f.id for f in program()}
    play = defaultdict(lambda: [0.0] * 6)
    for name in PLAY:
        for f, s in read_sums(name).items():
            play[f] = [a + b for a, b in zip(play[f], s)]
    states = read_sums("times_states.txt")
    out, off, all_of_it = [], 0, 0
    for f in sorted({*play, *states}, key=ids.get):
        s = play[f] if f in play and (play[f][0] >= ENOUGH or f not in states) else states[f]
        d, base, per = fit(s)
        if f in play:
            off += max(0, d)
            all_of_it += play[f][5]
        if f"{base}, {per}" != USUAL_TIME:
            out.append(f"{ids[f]}\t{base}\t{per}\n")
    TIMES.write_text("# how long the original's functions take (times.py): cycles a call, and 16ths of one for each access to memory by address\n" + "".join(out), newline="\n")
    print(len(out), "functions' times written,", len(play), "of them from play; off there by", f"{100 * (off / max(1, all_of_it)) ** .5:.1f}%")


if __name__ == "__main__":
    main()
