"""Reads what trace.c wrote (work/decomp/trace/<part>/)."""
import mmap
import os
import struct
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WORK = Path(os.environ.get("RONDO_WORK") or ROOT / "work" / "decomp")
TRACE = WORK / "trace"
INSN = struct.Struct("<HBB7sBII4xQ6H4x")   # trace.c's Insn
FLOW = struct.Struct("<HBB7sBII4B24x")       # the same, with what flow.h found
CHUNK = 1024


def patiently(read):
    """does it again while another process is just putting the file there"""
    for _ in range(200):
        try:
            return read()
        except (PermissionError, FileNotFoundError):
            time.sleep(0.02)
    return read()


def put(path, text):
    """a whole new file at once: others may be reading it"""
    tmp = Path(path).with_suffix(f".{os.getpid()}.tmp")
    tmp.write_text(text, encoding="utf-8", newline="\n")
    patiently(lambda: os.replace(tmp, path))


def parts():
    return sorted(d for d in TRACE.iterdir() if (d / "insns.bin").exists() and d.name != "groups")


def offsets():
    out = {}
    for line in (WORK / "offsets.txt").read_text().split("\n"):
        if line.strip():
            n, o, s = line.split()
            out[n] = (int(o), int(s))
    return out


class Part:
    def __init__(self, d):
        self.dir = d
        raw = (d / "insns.bin").read_bytes()
        assert len(raw) % INSN.size == 0, (len(raw), INSN.size)
        self.insns = []
        for i in range(0, len(raw), INSN.size):
            r = INSN.unpack_from(raw, i)
            pc, bank, ln, b, n_mpr, image, called, count = r[:8]
            self.insns.append((pc, bank, b[:ln], image, called, count, r[8:8 + n_mpr]))
        m = (d / "mprs.bin").read_bytes()
        self.mprs = [tuple(m[i:i + 8]) for i in range(0, len(m), 8)]
        self._im = open(d / "images.bin", "rb")
        e = (d / "edges.bin").read_bytes()
        self.edges = [struct.unpack_from("<III", e, i) for i in range(0, len(e), 12)]

    def image(self, i):
        self._im.seek(i * 0x2000)
        return self._im.read(0x2000)


def flow():
    """(bank, address, first instruction's bytes) -> [takes, gives, changed (masks of program.py's REGS), times called],
    for every routine entered in any part; and all instructions that ran, as (bank, address, bytes)"""
    out, ran = {}, set()
    for d in parts():
        raw = (d / "insns.bin").read_bytes()
        for pc, bank, ln, b, _, _, called, takes, gives, entered, changed in FLOW.iter_unpack(raw):
            ran.add((bank, pc, b[:ln]))
            if entered:
                e = out.setdefault((bank, pc, b[:ln]), [0, 0, 0, 0])
                e[0] |= takes
                e[1] |= gives
                e[2] |= changed
                e[3] += called
    return out, ran


class States:
    """Machine states at routines' entries: (instruction index, state)."""

    def __init__(self, d, size):
        self.n = (size + CHUNK - 1) // CHUNK
        self.rec = 4 * (self.n + 1)
        self.idx = open(d / "states.idx", "rb")
        self.dat = open(d / "states.bin", "rb")
        self.count = os.path.getsize(d / "states.idx") // self.rec

    def insn(self, k):
        self.idx.seek(k * self.rec)
        return struct.unpack("<I", self.idx.read(4))[0]

    def part(self, k, off, size):
        """`size` bytes at `off` of state k"""
        a, b = off // CHUNK, (off + size + CHUNK - 1) // CHUNK
        self.idx.seek(k * self.rec + 4 + 4 * a)
        ids = struct.unpack(f"<{b - a}I", self.idx.read(4 * (b - a)))
        out = b""
        for i in ids:
            self.dat.seek(i * CHUNK)
            out += self.dat.read(CHUNK)
        return out[off - a * CHUNK:off - a * CHUNK + size]
