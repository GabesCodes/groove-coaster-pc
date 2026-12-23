"""The settings files: the original loaders in the emulator against today's
build of decomp/src/gamedata.cpp.

    python decomp/tests/test_settings.py                    # the real files and 600 altered ones, 25 seconds
    python decomp/tests/test_settings.py --sources <folder> # another copy of decomp/src

system.cfg (00635250), score.cfg (00668470), debug.cfg (00668AE0),
expconfig.cfg (006698E0) and trophy_reword.cfg (00669000). Both sides read the
same text with their own reader. Altered files have decimals where whole
numbers were and the other way round, texts, and settings left out.
"""
import argparse
import json
import pathlib
import random
import re
import struct
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from build_tests import OUT, run  # noqa: E402
from image import ROOT  # noqa: E402
from test_config import HEAP, Original  # noqa: E402

FILES = ("system", "score", "debug", "expconfig", "trophy_reword")
LISTS = ((0x28, 0x2C), (0x44, 0x48), (0x60, 0x64), (0x7C, 0x80), (0x98, 0x9C), (0xB4, 0xB8), (0xD0, 0xD4))
LATER = ((0xF0, 0xF4), (0x10C, 0x110), (0x128, 0x12C), (0x144, 0x148), (0x160, 0x164), (0x17C, 0x180))
SIZES = (0xF8, 0xDC, 0x80)
OBJECT, MANAGER, ROWS, WORDS = HEAP + 0x3000, HEAP + 0x800, HEAP + 0x900, HEAP + 0x2000


class Loaders(Original):
    """The original's functions that read the settings files, with the reader of test_config.py."""

    def __init__(self):
        """Also gives the program its list of files, sprintf_s, and what the player owns."""
        super().__init__()
        from unicorn import UC_HOOK_CODE
        self.mu.mem_write(0x404750, b"\xb8" + struct.pack("<I", MANAGER) + b"\xc3")       # Configs()
        import csv
        rows = {r["name"]: int(r["address"], 16) for r in csv.DictReader((ROOT / "decomp/functions.csv").open(encoding="utf-8"))}
        self.natives[0x505802] = lambda a: self.printed(a)
        for name, by in (("CNesysCommTask::HasAvatar", 7), ("CNesysCommTask::HasTitle", 5)):
            self.natives[rows[name]] = lambda a, by=by: int((a[0] - (a[0] >> 31 << 32)) * by + self.seed) % 3 != 0
            self.mu.mem_write(rows[name], b"\xc2\x04\x00")
            self.mu.hook_add(UC_HOOK_CODE, self.native, begin=rows[name], end=rows[name])
        self.mu.mem_write(0x505802, b"\xc3")
        self.mu.hook_add(UC_HOOK_CODE, self.native, begin=0x505802, end=0x505802)

    def printed(self, a):
        """sprintf_s with one number."""
        self.mu.mem_write(a[0], (self.string(a[2]).decode() % a[3]).encode() + b"\0")
        return 1

    def list(self, count, vector):
        """A list in the settings: the length written in the file, the real one, then the items."""
        first, last = self.words(OBJECT + vector + 12, 2)
        return self.words(OBJECT + count, 1) + (last - first >> 2,) + (self.words(first, last - first >> 2) if last > first else ())

    def case(self, kind, raw, seed, before, now, words):
        """What the original keeps from one file, as the bytes that trace_settings.cpp writes.
        `kind` is a place in FILES.
        `seed` decides what the player owns, `before` and `now` are trophies, `words` the command line."""
        self.raw, self.top, self.made, self.freed, self.order, self.seed = raw, HEAP + 0x4000, {}, set(), [], seed
        self.mu.mem_write(OBJECT, bytes(0x400))
        if kind < 4:
            for k, w in enumerate(words):
                self.mu.mem_write(WORDS + 64 * k, w + b"\0")
                self.mu.mem_write(ROWS + 4 * k, struct.pack("<I", WORDS + 64 * k))
            self.mu.mem_write(0x7D6EA0, struct.pack("<II", len(words), ROWS))
            if kind == 3:
                self.call(0x407FF0, ecx=OBJECT)
            self.call((0x635250, 0x668470, 0x668AE0, 0x6698E0)[kind], ecx=OBJECT)
            if kind < 3:
                return bytes(self.mu.mem_read(OBJECT, SIZES[kind]))
            numbers = self.words(OBJECT + 0x24) + sum((self.list(*x) for x in LISTS), ()) + self.words(OBJECT + 0xEC)
            numbers += sum((self.list(*x) for x in LATER), ()) + self.words(OBJECT + 0x198)
            return bytes(self.mu.mem_read(OBJECT, 0x23)) + struct.pack(f"<{len(numbers)}I", *numbers)
        # An empty list: the library checks that a list knows its owner.
        self.mu.mem_write(OBJECT, struct.pack("<I", OBJECT + 0x40))
        self.mu.mem_write(OBJECT + 0x40, struct.pack("<I", OBJECT))
        self.mu.mem_write(MANAGER, bytes(12))
        self.mu.mem_write(HEAP, b"data/trophy_reword.cfg\0")
        self.call(0x44F640, (HEAP,), edi=MANAGER)
        any_ = self.call(0x669000, (OBJECT if seed % 4 else 0, before & 0xFFFFFFFF, now & 0xFFFFFFFF, HEAP if seed % 9 else 0)) & 0xFF
        first, last = self.words(OBJECT + 12, 2)
        return struct.pack("<II", any_, (last - first) // 20) + (bytes(self.mu.mem_read(first, last - first)) if last > first else b"")


def alter(rng, text):
    """Another way to write some of the numbers. Lists and their lengths stay usable."""
    def put(m):
        """One setting, changed or not. Nothing at all leaves it out."""
        name, value = m[2].decode("latin1"), m[4]
        if rng.random() > 0.35:
            return m[0]
        if b"Num" in m[2]:
            value = rng.choice([value, b"0", b"-1", value + b".0", b"0.5", b'"' + value + b'"'])
        elif rng.random() < 0.12:
            return b""
        else:
            value = rng.choice([b"0", b"1", b"-3", b"7", b"1.0", b"0.4", b"-2.75", b"12.9", value + b".0" if b"." not in value else value.split(b".")[0] or b"0",
                                b'"5"', b'"text"'])
        assert name
        return m[1] + m[2] + m[3] + value
    return re.sub(rb"(?m)^([ \t]*)(\w+)([ \t]*=[ \t]*)(-?[\d.]+)(?=[ \t\r\n/])", put, text)


def work(cases):
    """The original's answers for some files."""
    original = Loaders()
    return [original.case(*c) for c in cases]


def describe(kind, want, have):
    """The first place where two answers differ, as a line of text."""
    k = next((i for i, (x, y) in enumerate(zip(want, have)) if x != y), min(len(want), len(have)))
    k = k & ~3 if kind < 3 else k
    show = lambda b: struct.unpack_from("<i", b, k)[0] if len(b) >= k + 4 else None                  # noqa: E731
    return f"{FILES[kind]}.cfg +{k:x}: original {show(want)}, this build {show(have)}"


def main():
    """Proves that both read the same from every file. Returns 1 when one differs, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cases", type=int, default=600)
    p.add_argument("--seed", type=int, default=471)
    p.add_argument("--jobs", type=int, default=8)
    p.add_argument("--sources", default=str(ROOT / "decomp/src"))
    a = p.parse_args()
    folder = pathlib.Path(a.sources).resolve()
    name = "trace_settings" if folder == ROOT / "decomp/src" else "trace_settings_other"
    work_ = OUT / name
    work_.mkdir(parents=True, exist_ok=True)
    text = (ROOT / "decomp/tests/trace_settings.cpp").read_text(encoding="utf-8").replace('"../src/', f'"{folder.as_posix()}/')
    (work_ / "trace_settings.cpp").write_text(text, encoding="utf-8")
    # gamedata.cpp also holds functions this test never calls, and their helpers are missing here.
    run("32", f'cl /nologo /std:c++20 /permissive /fp:strict /EHsc /utf-8 /bigobj /W0 /MT /O2 /Fo:"{work_}\\\\" '
              f'/FI"{ROOT}\\port\\flow\\prefix.h" "{work_}\\trace_settings.cpp" /Fe:{name}.exe /link /FORCE:UNRESOLVED')
    data = pathlib.Path(json.loads((ROOT / "private/paths.json").read_text())["GC471_GAME_DIR"]) / "data"
    real = [(data / (f + ".cfg")).read_bytes() for f in FILES]
    rng, cases = random.Random(a.seed), []
    for kind, raw in enumerate(real):
        cases += [(kind, raw, s, *((0, 5) if s == 1 else (30, 100)), []) for s in ((1, 2, 5) if kind == 4 else (1,))]
    for _ in range(a.cases):
        kind = rng.randrange(5)
        words = [b"game.exe"] + [rng.choice([b"-window_mode", b"-debug_mode", b"-show_version", b"-other", b"1", b"2", b"-3", b"word"])
                                 for _ in range(rng.randrange(6))] if kind == 0 else []
        cases.append((kind, alter(rng, real[kind]), rng.randrange(1000), rng.randrange(-1, 150), rng.randrange(-1, 150), words))
    pack = lambda b: struct.pack("<I", len(b)) + b                                                 # noqa: E731
    (OUT / f"{name}.cases").write_bytes(struct.pack("<I", len(cases)) + b"".join(
        struct.pack("<i", k) + pack(raw) + struct.pack("<iiii", s, b, n, len(w)) + b"".join(map(pack, w)) for k, raw, s, b, n, w in cases))
    done = subprocess.run([str(OUT / f"{name}.exe"), str(OUT / f"{name}.cases"), str(OUT / f"{name}.out")])
    if done.returncode:
        raise SystemExit(f"{name} returned {done.returncode & 0xFFFFFFFF:#x}")
    with ProcessPoolExecutor(a.jobs) as pool:
        parts = list(pool.map(work, [cases[k::a.jobs] for k in range(a.jobs)]))
    want = [parts[k % a.jobs][k // a.jobs] for k in range(len(cases))]
    have, at, different = (OUT / f"{name}.out").read_bytes(), 0, []
    for k, (case, w) in enumerate(zip(cases, want)):
        if have[at:at + len(w)] != w:
            different.append((k, case[0], w, have[at:at + len(w)]))
            if case[0] > 2:                     # its length may be another, so the rest cannot be lined up
                break
        at += len(w)
    known = len([1 for k, *_ in different if k < 7])
    print(f"{len(cases)} files, 7 of them real: {len(different)} different ({known} real){'' if at == len(have) else ', stopped at one of another length'}")
    for k, kind, w, h in different[:10]:
        if kind < 3:
            fields = [i for i in range(0, len(w) - 3, 4) if w[i:i + 4] != h[i:i + 4]]
            print(f"  case {k}: {len(fields)} fields", "+" + " +".join(f"{i:x}" for i in fields[:40]))
        print("  ", describe(kind, w, h))
    return int(bool(different))


if __name__ == "__main__":
    raise SystemExit(main())
