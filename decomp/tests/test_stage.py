"""Every chart through the original loader and the decompiled one.

    python decomp/tests/test_stage.py                # every third chart, plus samples with items 2 and 17
    python decomp/tests/test_stage.py --step 1       # all charts, two minutes

Our program writes the chart files it read and everything its loader
made. The original constructor (005EF310), loader (005ECC30) and note setup
(005EB210) then read the same files in the emulator at 24-bit precision.
Fields must be identical, except those that pass through sine, cosine or
arctangent, which come from another runtime library and get a small tolerance.
"""
import argparse
import math
import pathlib
import struct
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data, song_program  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

FOLDER = OUT / "stages"
HEAP, TOP = 0x20000000, 0x100F0000
MISS, WINDOW = (236, 202, 168, 168), (202, 168, 134, 134)


class Original:
    """The original's chart loader in the emulator."""

    def __init__(self, fault=None):
        """`fault` is an address and the bytes to write there after a chart was loaded, for the control."""
        from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
        image = Image()
        self.mu = mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        mu.mem_map(0, 0x1000)                       # fs:[0], the exception list
        mu.mem_map(0x10000000, 0x100000)            # stack
        mu.mem_map(HEAP, 0x10000000)
        self.options, self.config, self.test, self.top = HEAP, HEAP + 0x1000, HEAP + 0x1400, HEAP + 0x1800
        allocate = (b"\xa1" + struct.pack("<I", self.top) + b"\x8b\x4c\x24\x04\x8d\x4c\x08\x0f\x83\xe1\xf0\x89\x0d" +
                    struct.pack("<I", self.top) + b"\xc3")
        for address in (0x63BCE0, 0x63BD20):
            mu.mem_write(address, allocate)
        for address, value, pop in ((0x4011D0, self.options, 0), (0x4011E0, self.config, 0), (0x401220, self.test, 0),
                                    (0x63BCC0, 0, 0), (0x63BD00, 0, 0), (0x5DB700, 0, 4), (0x5DB2C0, 0, 4), (0x5DB6E0, 0, 4),
                                    (0x5DB6C0, 0, 4), (0x5DE3D0, 0, 0), (0x436CC0, 0, 0)):
            mu.mem_write(address, b"\xb8" + struct.pack("<I", value) + b"\xc2" + struct.pack("<H", pop))
        self.data = bytes(mu.mem_read(BASE + 0x32F000, len(image.mem) - 0x32F000))    # .data as in the file
        self.fault = fault

    def call(self, address, this, *args):
        """Runs a method that takes its own arguments from the stack. Checks the stack and the precision afterwards."""
        from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_ESP, UC_X86_REG_FPCW
        mu = self.mu
        mu.mem_write(TOP, struct.pack(f"<{len(args) + 1}I", 0x100FF000, *args))
        mu.reg_write(UC_X86_REG_ESP, TOP)
        mu.reg_write(UC_X86_REG_ECX, this)
        mu.reg_write(UC_X86_REG_FPCW, 0x7F)
        mu.emu_start(address, 0x100FF000)
        if mu.reg_read(UC_X86_REG_ESP) != TOP + 4 * len(args) + 4 or mu.reg_read(UC_X86_REG_FPCW) != 0x7F:
            raise RuntimeError(f"{address:08x} did not return cleanly")

    def write(self, at, fmt, *v):
        """Writes values in the format of `struct`."""
        self.mu.mem_write(at, struct.pack("<" + fmt, *v))

    def load(self, level, item, files):
        """Loads a chart from its three files, any of which may be empty, with one item chosen.
        Returns the address of the stage and all memory in use, from HEAP on."""
        used = struct.unpack("<I", self.mu.mem_read(self.top, 4))[0] if hasattr(self, "used") else HEAP + 0x2000
        self.mu.mem_write(HEAP, b"\0" * (used - HEAP))
        self.mu.mem_write(BASE + 0x32F000, self.data)
        self.used = True
        self.write(self.options + 0xCD0, "i4xi", level, item)
        self.write(self.config + 0x50, "f", 0.45)
        self.write(self.config + 0x9C, "17i", *MISS, *WINDOW, *WINDOW, 0, 0, 0, 0, 34)
        self.write(self.test + 0x64, "i", 1)
        at, args = HEAP + 0x2000, []
        for data in files:
            self.mu.mem_write(at, data)
            args += [at if data else 0, len(data)]
            at = (at + len(data) + 0x1F) & ~0xF
        stage, at = at, at + 0x200
        self.write(self.top, "I", at)
        self.call(0x5EF310, stage)
        self.call(0x5ECC30, stage, *args)
        if self.fault:                              # change one stored number, see main()
            self.mu.mem_write(*self.fault)
        self.call(0x5EB210, stage)
        end = struct.unpack("<I", self.mu.mem_read(self.top, 4))[0]
        return stage, bytes(self.mu.mem_read(HEAP, end - HEAP))


class Reader:
    """The original's objects, walked in the order trace_stage.cpp writes them."""

    def __init__(self, stage, heap):
        """`out` and `names` collect the bytes and what they are, for compare()."""
        self.s, self.h, self.out, self.names = stage - HEAP, heap, [], []

    def u(self, at):
        """The unsigned number at a place in the memory."""
        return struct.unpack_from("<I", self.h, at)[0]

    def raw(self, name, at, size):
        """Takes `size` bytes as they are."""
        self.names.append((name, size))
        self.out.append(self.h[at:at + size])

    def number(self, name, v):
        """Takes a number that the original does not keep in this form."""
        self.names.append((name, 4))
        self.out.append(struct.pack("<i", v))

    def list(self, name, pointer, count, size):
        """Takes the length of an array and its items. Without a pointer the length is 0."""
        self.number(name + ".count", count if pointer else 0)
        if pointer:
            self.raw(name, pointer - HEAP, count * size)

    def field(self, name, offset, count, *sizes):
        """Takes arrays of the same length whose pointers follow one another.
        `sizes` are the bytes of an item in each."""
        for k, size in enumerate(sizes):
            self.list(f"{name}{k}", self.u(offset + 4 + 4 * k), self.u(count), size)

    def text(self, at):
        """Takes the length of a text and its letters."""
        a = self.u(at) - HEAP
        b = self.h.index(b"\0", a)
        self.number("name", b - a)
        self.raw("name", a, b - a)

    def walk(self):
        """Takes the whole stage. Returns all bytes together."""
        s = self.s
        self.raw("times", s + 4, 12)
        self.field("tempo", s + 0x10, s + 0x10, 4, 4)
        for name, o in (("earlyStarts", 0x1C), ("earlies", 0x34), ("lates", 0x4C), ("lateEnds", 0x64)):
            a, b = self.u(s + o + 12), self.u(s + o + 16)
            self.number(name, (b - a) // 12)
            for t in range(a - HEAP, b - HEAP, 12):
                self.field(name, t, t, 4, 8)
        self.raw("route colors", s + 0x7C, 28)
        self.field("route", s + 0x98, s + 0x98, 4, 24)
        self.field("path", s + 0xA4, s + 0xA4, 4, 16)
        self.raw("path length", s + 0xB0, 4)
        for name, o, size in (("camera", 0xFC, 68), ("effect", 0x108, 52), ("event", 0x114, 8), ("back", 0x120, 48)):
            self.field(name, s + o, s + o, 4, size)
        for o in (0x12C, 0x134):
            n = self.u(s + o)
            self.number("names", n)
            for i in range(n):
                self.text(self.u(s + o + 4) - HEAP + 8 * i)
        n, base = self.u(s + 0x13C), self.u(s + 0x140)
        self.number("props", n)
        for i in range(n):
            p = base - HEAP + 220 * i
            self.raw("prop", p + 0x4C, 0x4C)
            for name, o, size in (("shows", 0x98, 1), ("moves", 0xA4, 12), ("scales", 0xB0, 12), ("turns", 0xBC, 12), ("colors", 0xC8, 16)):
                self.field(name, p + o, p + o, 8, size)
            parent = self.u(p + 0xD4)
            self.number("parent", (parent - base) // 220 if parent else -1)
            self.raw("prop end", p + 0xD8, 4)
        a, b = self.u(s + 0x144 + 12), self.u(s + 0x144 + 16)
        self.list("cuts", a if b > a else 0, (b - a) // 4, 4)
        self.number("has flags", self.h[s + 0x15C])
        self.raw("flag size", s + 0x160, 8)
        a, b = self.u(s + 0x168 + 12), self.u(s + 0x168 + 16)
        self.number("flag rows", (b - a) // 24)
        for t in range(a - HEAP, b - HEAP, 24) if a else ():
            c, d = self.u(t + 12), self.u(t + 16)
            self.list("flags", c if d > c else 0, d - c, 1)
        self.number("changed", self.h[s + 0x180])
        counts, times, notes = (self.u(s + o + 12) - HEAP for o in (0xB4, 0xCC, 0xE4))
        lanes = (self.u(s + 0xB4 + 16) - HEAP - counts) // 4
        self.number("lanes", lanes)
        for lane in range(lanes):
            n = self.u(counts + 4 * lane)
            self.list("note times", self.u(times + 4 * lane), n, 4)
            self.number("notes", n)
            for i in range(n):
                p = self.u(notes + 4 * lane) - HEAP + 0x11C * i
                self.raw("note", p, 0x8C)
                self.raw("note2", p + 0x98, 0x6C)
                m = self.u(p + 0x88)
                self.list("note path", self.u(p + 0x8C), m, 16)
                for k in (0x90, 0x94):
                    self.list("ribbon", self.u(p + k), m * 3, 4)
        return b"".join(self.out)


SOFT = {"ribbon": None, "note2": (0xD8 - 0x98, 0xE4 - 0x98, 0xF0 - 0x98, 0xFC - 0x98, 0x100 - 0x98, 0x104 - 0x98)}


def views(original, stage, want, tally, late=0):
    """005E8E00 and 005E9590 at the sampled times, in the original. late is for the control."""
    out = 0x10000100
    for at in range(0, len(want), 56):
        t, *new = struct.unpack_from("<i13f", want, at)
        if not all(map(math.isfinite, new)):
            # Song 199 opens on a camera key that is not a number.
            tally["count"]["unusable"] = tally["count"].get("unusable", 0) + 1
            continue
        original.call(0x5E8E00, stage, out, t + late)
        old = struct.unpack("<3f", original.mu.mem_read(out, 12))
        original.call(0x5E9590, stage, out, t + late, 1)
        eye = struct.unpack("<9f4xf", original.mu.mem_read(out, 44))
        old += eye
        # Positions carry the rounding of the camera distance, directions do not.
        reach = max(1.0, math.dist(eye[:3], eye[3:6]))
        for i, (x, y) in enumerate(zip(old, new)):
            off = abs(x - y) / (reach if 3 <= i < 9 else 1.0)
            if not off <= (0 if i < 3 or i == 12 else tally["limit"]["view"]):
                return f"view at {t} ms, value {i}: original {x!r} new {y!r}"
            if i >= 3:
                tally["worst"]["view"] = max(tally["worst"].get("view", 0), off)
        tally["count"]["view"] = tally["count"].get("view", 0) + 1
    return None


def compare(reader, want, tally):
    """Why the original's stage is not the one our loader made, or None.
    Small differences allowed by `tally` are counted there."""
    got = b"".join(reader.out)
    if len(got) != len(want):
        return f"sizes {len(got)} and {len(want)}"
    at = 0
    a, b = np.frombuffer(got, np.uint8), np.frombuffer(want, np.uint8)
    for name, size in reader.names:
        if got[at:at + size] != want[at:at + size]:
            where = np.flatnonzero(a[at:at + size] != b[at:at + size]) // 4 * 4
            if name not in SOFT:
                return f"{name} +{where[0]:x}: original {got[at + where[0]:at + where[0] + 4].hex()} new {want[at + where[0]:at + where[0] + 4].hex()}"
            for w in sorted(set(where.tolist())):
                x, y = (struct.unpack_from("<f", d, at + w)[0] for d in (got, want))
                group = "ribbon"
                if name == "note2":
                    o = w + 0x98
                    group = "offset" if 0xD8 <= o < 0xE4 else "angle" if 0xF0 <= o < 0xFC else "arc" if o == 0x100 else ""
                    if not group:
                        return f"note +{o:x}: original {x!r} new {y!r}"
                off = abs(math.remainder(x - y, 360.0)) if group == "angle" else abs(x - y)
                if not off <= tally["limit"][group]:
                    return f"{name} {group} +{w:x}: original {x!r} new {y!r}"
                tally["worst"][group] = max(tally["worst"].get(group, 0), off)
                tally["count"][group] = tally["count"].get(group, 0) + 1
                if group == "angle" and w == 0xF0 - 0x98:
                    # 005D2E50 tests the flick at the angle and 20 degrees to both sides
                    for turn in (-20, 0, 20):
                        if math.floor((x + turn + 22.5) / 45) % 8 != math.floor((y + turn + 22.5) / 45) % 8:
                            tally["sector"] += 1
        at += size
    return None


shared = {}


def job(work):
    """Loads some charts in both and compares them.
    Returns the problems, how many charts and notes, the tally and the kinds of notes."""
    exe, first, step, item, limit, env, fault = work
    path = FOLDER / f"{first}-{step}-{item}-{int(bool(fault))}.stage"
    done = subprocess.run([exe, str(path), str(first), str(step), str(item), str(limit)], env=env, capture_output=True, text=True)
    if done.returncode:
        return [f"{first}/{step} item {item}: {done.stderr.strip()}"], 0, 0, {"worst": {}, "count": {}}, set()
    tally = {"worst": {}, "count": {}, "sector": 0, "limit": {"ribbon": 2e-4, "offset": 2e-5, "angle": 0.01, "arc": 1e-6, "view": 1e-5}}
    problems, charts, notes, kinds = [], 0, 0, set()
    original = shared.get(fault) or shared.setdefault(fault, Original(fault))
    data = path.read_bytes()
    path.unlink()
    at = 0
    while at < len(data):
        song, level, item = struct.unpack_from("<3i", data, at)
        at += 12
        files = []
        for _ in range(5):
            size = struct.unpack_from("<i", data, at)[0]
            files.append(data[at + 4:at + 4 + size])
            at += 4 + size
        try:
            stage, heap = original.load(level, item, files[:3])
            reader = Reader(stage, heap)
            reader.walk()
            problem = compare(reader, files[3], tally) or views(original, stage, files[4], tally)
            if fault:
                tally["count"]["late"] = tally["count"].get("late", 0) + bool(views(original, stage, files[4], tally, 1))
        except Exception as e:      # noqa: BLE001  any emulator failure is reported
            shared.pop(fault, None)
            original = Original(fault)
            problem = f"FAILED {type(e).__name__} {e}"
        if problem:
            problems.append(f"{song}/{level} item {item}: {problem}")
        else:
            kinds |= {struct.unpack("<i", d[4:8])[0] for (n, _), d in zip(reader.names, reader.out) if n == "note"}
            notes += sum(n == "note" for n, _ in reader.names)
        charts += 1
    return problems, charts, notes, tally, kinds


def main():
    """Proves that both loaders make the same of every chart.
    Returns 1 when one differs or the control notices nothing, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--step", type=int, default=3, help="use every n-th chart, 1 for all (two minutes)")
    p.add_argument("--jobs", type=int, default=12)
    a = p.parse_args()
    clock = time.time()
    exe = str(song_program("trace_stage"))
    print(f"built, {time.time() - clock:.0f}s", flush=True)
    FOLDER.mkdir(parents=True, exist_ok=True)
    env, parts = game_data(), a.jobs * 4
    whole = [(exe, i * a.step, parts * a.step, 0, 9999, env, None) for i in range(parts)]
    items = [(exe, 5 + 7 * i, 120, item, 8, env, None) for item in (2, 17) for i in range(a.jobs)]
    # Negative control: 0.2f, the spacing of hold paths at 0x6FBBF8, becomes 0.21f in the original.
    control = [(exe, 40 * i + 2, 1000, 0, 2, env, (0x6FBBF8, struct.pack("<f", 0.21))) for i in range(12)]
    with ProcessPoolExecutor(a.jobs) as pool:
        results = []
        for r in pool.map(job, whole + items + control):
            results.append(r)
            if len(results) in (1, len(whole), len(whole) + len(items)):
                print(f"{len(results)} of {len(whole + items + control)} jobs, {time.time() - clock:.0f}s", flush=True)
    checked, faulty = results[:-len(control)], results[-len(control):]
    wrong = [w for r in checked for w in r[0]]
    worst, count = {}, {}
    for r in checked:
        for g, v in r[3].get("worst", {}).items():
            worst[g] = max(worst.get(g, 0), v)
        for g, v in r[3].get("count", {}).items():
            count[g] = count.get(g, 0) + v
    print(f"{sum(r[1] for r in checked)} loads, {sum(r[2] for r in checked)} notes, kinds {sorted(set().union(*(r[4] for r in checked)))}, "
          f"{len(wrong)} differ; {time.time() - clock:.0f}s")
    print("fields and camera views through sine, cosine or arctangent, not bit-identical (count, largest difference):",
          {g: (count[g], float(f"{worst[g]:.3g}")) for g in worst}, "views skipped, not a number:", count.get("unusable", 0), "flick sectors changed:", sum(r[3].get("sector", 0) for r in checked))
    noticed = sum("FAILED" not in w for r in faulty for w in r[0])
    print(f"control: {noticed} of {sum(r[1] for r in faulty)} loads noticed the changed constant, "
          f"{sum(r[3]['count'].get('late', 0) for r in faulty)} noticed views one millisecond late")
    for w in wrong[:12]:
        print("  ", w)
    return int(bool(wrong) or not noticed)


if __name__ == "__main__":
    raise SystemExit(main())
