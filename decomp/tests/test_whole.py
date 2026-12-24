"""Whole charts: the original's judging and scoring against ours.

    python decomp/tests/test_whole.py                 # judge and score alone, about a minute
    python decomp/tests/test_whole.py --arcade        # the arcade EXE itself, about a minute
    python decomp/tests/test_whole.py --charts 400    # more charts
    python decomp/tests/test_whole.py --branches      # which branches of 005D68E0 the plays take

Run it without --arcade first: the arcade EXE then plays the same input, in the
running game, through its own input code. --exe takes another EXE.

Our program writes its notes, 60 Hz input and state. The original
constructor, setup, update and score functions then run in the emulator on the
same data at 24-bit precision, and every field must agree on every frame.
"""
import argparse
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import time
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data, song_program  # noqa: E402
from image import BASE, ROOT, Image  # noqa: E402

FOLDER = OUT / "traces"
ARCADE = OUT / "traces-arcade"
UPDATE, OVERLAY = 0x5D68E0, 0x5D68E0 + 0x100D       # Judge::Update up to the debug overlay, which is left out
SCORE = [("f", o) for o in (0x24, 0x2C, 0x30, 0x4C, 0x50, 0x54, 0x5C, 0x158, 0xF8)] + [
    ("i", o) for o in (0x28, 0x34, 0x38, 0x3C, 0x40, 0x44)] + [("B", 0x60), ("B", 0x61), ("B", 0x62)] + [
    ("i", o) for o in (0x64, 0x68, 0x6C, 0x70, 0x74, 0x78, 0x7C, 0x80, 0x84, 0x88, 0x8C, 0x90, 0x94, 0x98, 0x9C, 0xA4, 0xA8)]
NAMES = ("perfectScore base chainBonus shownGauge gauge units gaugeScale point possible maxChain chain lastChain brokenChain "
         "brokenAt best noMiss allGreat allAdlib finishedAt adlibTotal adlibSeen adlibHit bonusAt miss good cool great result0 "
         "result1 time0 time1 level0 level1 diff0 diff1 feedback feedbackTime freeTap shields breaks hitsL hitsR freeL freeR "
         "current kind sides index child shot hit current1 kind1 sides1 index1 child1 shot1 hit1 "
         "hitFlag30 hitAdlib freeTapL freeTapR lastHit lastChild lastHit1 lastChild1").split()
STATE = len(NAMES)


class Original:
    """The original objects, alive in emulated memory."""

    def __init__(self, image, fault=None):
        """Makes the objects around the judge. `fault` is an address and the bytes to write there, for the control."""
        from unicorn import UC_ARCH_X86, UC_MODE_32, Uc
        self.mu = mu = Uc(UC_ARCH_X86, UC_MODE_32)
        mu.mem_map(BASE, (len(image.mem) + 0xFFF) & ~0xFFF)
        mu.mem_write(BASE, image.mem)
        mu.mem_map(0, 0x1000)                          # fs:[0], the exception list
        mu.mem_map(0x10000000, 0x100000)               # stack
        mu.mem_map(0x20000000, 0x8000000)              # heap
        self.heap = 0x20000000
        self.levels = {}
        self.held = [0] * 10
        d = self.data = self.alloc(0x4000)
        self.stages, self.options, self.config, self.test, self.rule, self.item, self.display, self.stage, self.input = (
            d + 0x400 * k for k in range(9))
        self.options += 0x2000
        for address, value, pop in ((0x401340, self.stages, 0), (0x412230, self.stage, 0), (0x4011D0, self.options, 0),
                                    (0x4011E0, self.config, 0), (0x401220, self.test, 0), (0x401260, self.rule, 0),
                                    (0x401240, self.display, 0), (0x5CE490, self.item, 0), (0x63BB00, 0, 0),
                                    (0x505712, 0, 0), (0x659270, 0, 4), (0x5D5DE0, 0, 8), (0x63BD00, 0, 0)):
            self.returns(address, value, pop)
        # Small stand-ins, written as machine code because they run constantly.
        t = self.table = d + 0x3000      # heap top, frame, then per-button tables
        w = lambda v: struct.pack("<I", v)                              # noqa: E731
        button = b"\x8b\x44\x24\x08"                                    # mov eax,[esp+8]
        for address, code in (
                # operator new: take the heap top, move it up to the next 16 bytes
                (0x63BD20, b"\xa1" + w(t) + b"\x8b\x4c\x24\x04\x8d\x4c\x08\x0f\x83\xe1\xf0\x89\x0d" + w(t) + b"\xc3"),
                # Direction(player, stick, frame), HeldFrames, IsPressed: table lookups
                (0x659390, button + b"\x8b\x04\x85" + w(t + 0x10) + b"\xc2\x0c\x00"),
                (0x6594D0, button + b"\x8b\x04\x85" + w(t + 0x20) + b"\xc2\x0c\x00"),
                (0x659640, button + b"\x0f\xb6\x80" + w(t + 0x50) + b"\xc2\x0c\x00"),
                # IsDown is asked about this frame or two frames earlier
                (0x659570, b"\x8b\x44\x24\x0c\x3b\x05" + w(t + 4) + button + b"\x75\x0a\x0f\xb6\x80" + w(t + 0x60) +
                 b"\xc2\x0c\x00\x0f\xb6\x80" + w(t + 0x70) + b"\xc2\x0c\x00")):
            mu.mem_write(address, code)
        if fault:
            mu.mem_write(fault[0], fault[1])

    def watch(self, seen):
        """Collects (end of a block, start of the next) inside Judge::Update."""
        from unicorn import UC_HOOK_BLOCK
        before = [0]

        def block(mu, at, size, _):
            """Called for each piece of code without a jump."""
            seen.add((before[0], at))
            before[0] = at + size
        self.mu.hook_add(UC_HOOK_BLOCK, block, begin=UPDATE, end=OVERLAY)

    def alloc(self, size):
        """The address of a new block of memory."""
        at = self.heap
        self.heap += (size + 15) & ~15
        return at

    def returns(self, address, value, pop):
        """Replaces a function by one that returns `value` and takes `pop` bytes of arguments from the stack."""
        self.mu.mem_write(address, b"\xb8" + struct.pack("<I", value) + b"\xc2" + struct.pack("<H", pop))

    def call(self, address, this, *args):
        """Runs a method and returns eax. Checks the stack and the precision afterwards.
        Memory taken by the update of a frame is free again at the next one."""
        from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP, UC_X86_REG_FPCW)
        mu, top = self.mu, 0x100F0000
        if address not in (0x5D68E0, 0x5CF930):
            self.write(self.table, "I", self.heap)
        mu.mem_write(top, struct.pack(f"<{len(args) + 1}I", 0x100FF000, *(a & 0xFFFFFFFF for a in args)))
        mu.reg_write(UC_X86_REG_ESP, top)
        mu.reg_write(UC_X86_REG_ECX, this)
        mu.reg_write(UC_X86_REG_FPCW, 0x7F)
        mu.emu_start(address, 0x100FF000)
        if mu.reg_read(UC_X86_REG_ESP) != top + 4 * len(args) + 4:
            raise RuntimeError(f"{address:08x} did not return cleanly")
        if mu.reg_read(UC_X86_REG_FPCW) != 0x7F:
            raise RuntimeError(f"{address:08x} left another FPU control word")
        if address not in (0x5D68E0, 0x5CF930):          # frame allocations are all freed again
            self.heap = self.read(self.table, "I")[0]
        return mu.reg_read(UC_X86_REG_EAX)

    def write(self, at, fmt, *v):
        """Writes values in the format of `struct`."""
        self.mu.mem_write(at, struct.pack("<" + fmt, *v))

    def read(self, at, fmt):
        """Reads values in the format of `struct`, as a tuple."""
        return struct.unpack("<" + fmt, self.mu.mem_read(at, struct.calcsize("<" + fmt)))

    def vector(self, words):
        """The six words of a std::vector with these numbers."""
        at = self.alloc(4 * len(words) + 4)
        self.write(at, f"{len(words)}I", *words)
        return [0, 0, 0, at, at + 4 * len(words), at + 4 * len(words)]

    def start(self, difficulty, item, changed, tempos, lanes):
        """Sets up judge and score for one play.
        `lanes` are the notes as they lie in memory, `tempos` pairs of time and tempo."""
        self.write(self.config + 0x30, "I", 32)
        self.write(self.config + 0x54, "iiiiii", 200, 1, 250, 200, 0, 0)
        self.write(self.config + 0x6C, "f", 0.25)
        self.write(self.item + 0x3C, "i", 100)
        self.write(self.item + 0x48, "i", 100)
        self.write(self.options + 0xCD8, "i", item)
        times = self.vector([t for t, _ in tempos])[3]
        bpms = self.vector([b for _, b in tempos])[3]
        self.write(self.stage + 0x10, "III", len(tempos), times, bpms)
        self.write(self.stage + 0x180, "B", changed)
        self.returns(0x5CE4C0, difficulty, 0)
        self.judge, self.score = self.alloc(0x200), self.alloc(0x200)
        self.returns(0x412250, self.judge, 4)
        self.call(0x5D4B80, self.judge, 0, 1)
        pointers = []
        for lane in lanes:
            at = self.alloc(len(lane) + 16)
            self.mu.mem_write(at, lane)
            pointers.append(at)
        self.call(0x5D4510, self.judge, *self.vector(pointers), *self.vector([len(x) // 0x11C for x in lanes]), self.input)
        self.call(0x5CE070, self.score, 0, -1)
        self.call(0x5CFA90, self.score)

    def step(self, now, frame, level):
        """Plays one frame at `now` ms.
        `level` has a bit for each switch: 0 to 4 of the left booster, 5 to 9 of the right one."""
        self.levels[frame] = level
        self.levels.pop(frame - 8, None)
        for b in range(10):
            self.held[b] = self.held[b] + 1 if level >> b & 1 else 0
        old, older = self.levels.get(frame - 1, 0), self.levels.get(frame - 2, 0)
        bits = lambda v: bytes(v >> b & 1 for b in range(10))           # noqa: E731

        def stick(v):                                   # 0062E290 and 0062D880, up over down, left over right
            """The direction of a stick as a number from 1 to 9, 5 for the middle."""
            return 5 + (-1 if v & 4 else 1 if v & 8 else 0) + 3 * (1 if v & 1 else -1 if v & 2 else 0)
        # 00659390, 0062DC60 (held frames count from 1), 0062DFB0, 0062DF50
        self.mu.mem_write(self.table, struct.pack("<2I", self.heap, frame) + bytes(8) + struct.pack("<2I", stick(level & 15), stick(
            level >> 5 & 15)) + bytes(8) + struct.pack("<10I", *self.held) + bytes(8) + bits(level & ~old) + bytes(6) + bits(level) +
            bytes(6) + bits(older))
        self.call(0x5D68E0, self.judge, now, frame)
        self.call(0x5CF930, self.score, now)

    def bit(self, at, i):
        """std::deque<bool>, 16 to a block"""
        blocks, size, offset = self.read(at + 0x10, "III")
        k = offset + i
        return self.read(self.read(blocks + 4 * (k // 16 % size), "I")[0] + k % 16, "B")[0]

    def state(self, lanes):
        """Every value that is compared, in the order of NAMES. Floats are given as their bits."""
        raw = self.mu.mem_read(self.score, 0x170)
        out = [struct.unpack_from("<" + ("I" if f == "f" else f), raw, o)[0] for f, o in SCORE]
        j = bytes(self.mu.mem_read(self.judge, 0x1C0))
        g = lambda f, o: struct.unpack_from("<" + f, j, o)[0]          # noqa: E731
        out += [g("i", 0xF0), g("i", 0xF4), g("B", 0xEC), g("i", 0x180), g("i", 0x184)]
        out += [*self.read(g("I", 0x18C + 12), "ii"), *self.read(g("I", 0x1A4 + 12), "ii")]
        for i in range(2):
            if i < lanes:
                out += [self.read(g("I", v + 12) + 4 * i, "i")[0] for v in (0x3C, 0x108, 0x120, 0x150, 0x168)]
                out += [self.bit(self.judge + 0xCC, i), self.bit(self.judge + 0xAC, i)]
            else:
                out += [0] * 7
        out += [g("B", 0xA9), g("B", 0xAA), g("B", 0xED), g("B", 0xEE)]
        for i in range(2):
            out += [self.read(g("I", v + 12) + 4 * i, "i")[0] if i < lanes else 0 for v in (0x6C, 0x84)]
        return out

    def marks(self, lanes):
        """What became of each note: when it was finished, its grade, its shields and both boosters."""
        out = []
        first = self.read(self.judge + 0x18 + 12, "I")[0]
        for i in range(lanes):
            a, b = self.read(first + 24 * i + 12, "II")
            for p in self.read(a, f"{(b - a) // 4}I"):
                c, d = self.read(p + 12, "II")
                for m in self.read(c, f"{(d - c) // 4}I"):
                    finish, grade = self.read(m, "ii")
                    saved, spent = self.read(m + 0x31, "BB")
                    part, end = self.read(m + 0x18 + 12, "II")
                    sides = [self.read(part + 0x28 * s, "4i") if part + 0x28 * s < end else (0, 0, 0, 0) for s in range(2)]
                    out.append((finish, grade, saved, spent, self.read(m + 0x34, "i")[0], *sides[0], *sides[1]))
        return out


def check(path, fault=None, watch=None):
    """Plays a recorded play in the original and compares every frame.
    Returns the first difference or None, the frames, how many of each grade, the kinds of notes and their number."""
    data = pathlib.Path(path).read_bytes()
    at = 0

    def take(fmt):
        """The next values from the file."""
        nonlocal at
        v = struct.unpack_from("<" + fmt, data, at)
        at += struct.calcsize("<" + fmt)
        return v
    magic, song, difficulty, item, changed = take("5i")
    first = 1 if magic == 0x32474A47 else 0         # the arcade program judges from frame 1
    tempos = [take("ii") for _ in range(take("i")[0])]
    lanes = []
    for _ in range(take("i")[0]):
        size = take("i")[0] * 0x11C
        lanes.append(data[at:at + size])
        at += size
    frames = take("i")[0]
    o = Original(Image(), fault)
    if watch is not None:
        o.watch(watch)
    o.start(difficulty, item, changed, tempos, lanes)
    layout = f"{9}I{STATE - 9}i"
    name = f"{song}/{difficulty} item {item}"

    def compare(frame):
        """What differs after a frame, or None."""
        want, got = list(take(layout)), o.state(len(lanes))
        bad = [f"{NAMES[k]} original {got[k]:#x} new {want[k]:#x}" for k in range(STATE)
               if got[k] & 0xFFFFFFFF != want[k] & 0xFFFFFFFF]
        return f"{name} frame {frame}: " + ", ".join(bad[:6]) if bad else None
    problem = compare(-1)
    done = 0
    for f in range(first, first + frames):
        if problem:
            break
        level = take("i")[0]
        o.step(int(struct.unpack("<f", struct.pack("<f", f * 16.666666030883789))[0]), f, level)
        problem = compare(f)
        done += 1
    grades = [0, 0, 0, 0]
    kinds = set()
    if not problem:
        original = o.marks(len(lanes))
        new = [take("13i") for _ in original]
        if new != original:
            k = next(i for i in range(len(new)) if new[i] != original[i])
            problem = f"{name} mark {k}: original {original[k]} new {new[k]}"
        for _, g, *_ in original:
            grades[g] += 1
    for lane in lanes:
        kinds |= {(struct.unpack_from("<i", lane, i)[0]) for i in range(0, len(lane), 0x11C)}
    return problem, done, grades, kinds, sum(len(x) // 0x11C for x in lanes)


def branches(path):
    """The first difference in a play, or None, and the ways that Judge::Update() took."""
    seen = set()
    return check(path, watch=seen)[0], seen


def report_branches(pool, traces):
    """Prints which branches of Judge::Update() the plays take. Returns the differences found on the way."""
    from capstone import CS_ARCH_X86, CS_MODE_32, Cs
    results = list(pool.map(branches, traces))
    seen = set().union(*(r[1] for r in results))
    both, one, never = 0, [], []
    for i in Cs(CS_ARCH_X86, CS_MODE_32).disasm(Image().bytes(UPDATE, OVERLAY - UPDATE), UPDATE):
        if i.mnemonic[0] == "j" and i.mnemonic != "jmp":
            end = i.address + i.size
            taken, fell = (end, int(i.op_str, 16)) in seen, (end, end) in seen
            both += taken and fell
            if taken != fell:
                one.append(f"+{i.address - UPDATE:x} {'taken' if taken else 'not taken'}")
            elif not taken:
                never.append(f"+{i.address - UPDATE:x}")
    print(f"005D68E0 before the debug overlay: {both + len(one) + len(never)} conditional branches, {both} taken both ways")
    print(f"only one way ({len(one)}):", ", ".join(one))
    print(f"never reached ({len(never)}):", ", ".join(never))
    return [r[0] for r in results if r[0]]


def play_arcade(job):
    """The arcade EXE plays a part of the recorded plays, without a display and in a profile of its own."""
    exe, part, names, env, more = job
    folder = ARCADE / f"run{part}"
    folder.mkdir()
    (folder / "list.txt").write_text("\n".join(names))
    env = dict(env, **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    try:
        code = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), "--replay", str(folder / "list.txt"), str(ARCADE), *more],
                              env=env, cwd=folder, timeout=120).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    log = folder / "arcade.log"
    return code, [x.strip() for x in log.read_text(errors="replace").splitlines() if "Failed" in x or "Stopped" in x] if log.exists() else []


def record(job):
    """Has trace_judge.exe play some charts. Returns its exit code and what it said."""
    exe, folder, seed, first, step, count, item, env = job
    done = subprocess.run([exe, folder, str(seed), str(first), str(step), str(count), str(item)], env=env, capture_output=True, text=True)
    return done.returncode, done.stderr


def existing(a, clock):
    """What starts from the plays an earlier run recorded."""
    traces = sorted(map(str, FOLDER.glob("*.trace")), key=lambda t: -os.path.getsize(t))
    if not traces:
        raise SystemExit("Run test_whole.py without options first")
    with ProcessPoolExecutor(a.jobs) as pool:
        if a.branches:
            wrong = report_branches(pool, traces)
            print(f"{len(traces)} plays, {len(wrong)} differ; {time.time() - clock:.0f}s")
            return int(bool(wrong))
        if ARCADE.exists():
            shutil.rmtree(ARCADE)
        ARCADE.mkdir()
        env = game_data()
        parts = min(a.jobs, len(traces), 8)
        runs = list(pool.map(play_arcade, [(a.exe, k, traces[k::parts], env, a.more.split()) for k in range(parts)]))
        broken = [r for r in runs if r[0] or r[1]]
        made = sorted(map(str, ARCADE.glob("*.trace")), key=lambda t: -os.path.getsize(t))
        print(f"{len(made)} of {len(traces)} plays recorded in the arcade EXE, {time.time() - clock:.0f}s")
        results = list(pool.map(check, made))
        control = list(pool.map(check, made[-24:], [(0x6E7BD4, struct.pack("<f", 99.0))] * 24))
    wrong = [r[0] for r in results if r[0]] + [str(b) for b in broken]
    if len(made) != len(traces):
        wrong.append("not every play was recorded")
    print(f"{len(results)} plays, {sum(r[1] for r in results)} frames, {sum(r[4] for r in results)} notes, "
          f"miss/good/cool/great {[sum(r[2][g] for r in results) for g in range(4)]}")
    print(f"{len(wrong)} plays differ; control: {sum(1 for r in control if r[0])} of {len(control)} noticed the changed constant; "
          f"{time.time() - clock:.0f}s")
    for w in wrong[:12]:
        print("  ", w)
    return int(bool(wrong) or not any(r[0] for r in control))


def main():
    """Proves that judge and score do the same in every frame.
    Returns 1 when a play differs or the control notices nothing, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--charts", type=int, default=28)
    p.add_argument("--seed", type=int, default=471)
    p.add_argument("--jobs", type=int, default=12)
    p.add_argument("--arcade", action="store_true")
    p.add_argument("--branches", action="store_true")
    p.add_argument("--more", default="", help="further options for the EXE, such as '--free 99' of the PC edition")
    p.add_argument("--exe", default=str(ROOT / "build/Win32/Release/gc471_arcade.exe"))
    a = p.parse_args()
    clock = time.time()
    if a.arcade or a.branches:
        return existing(a, clock)
    exe = song_program("trace_judge")
    if FOLDER.exists():
        shutil.rmtree(FOLDER)
    FOLDER.mkdir(parents=True)
    env = game_data()
    # Most charts without an item, and a few with each item that changes the rules.
    items = [(0, a.charts)] + [(i, max(2, a.charts // 20)) for i in (1, 2, 4, 6, 9, 11, 17, 20)]
    jobs = []
    for k, (item, n) in enumerate(items):
        step = max(1, 2867 // n)
        parts = 10 if item == 0 else 1
        for part in range(parts):
            jobs.append((str(exe), str(FOLDER), a.seed, (7 * k + part * step) % 2867, step * parts,
                         (n + parts - 1 - part) // parts, item, env))
    with ProcessPoolExecutor(a.jobs) as pool:
        for code, error in pool.map(record, jobs):
            if code:
                raise SystemExit(error)
        traces = sorted(FOLDER.glob("*.trace"), key=lambda t: -t.stat().st_size)
        print(f"{len(traces)} plays recorded, {time.time() - clock:.0f}s")
        results = list(pool.map(check, map(str, traces)))
        # Negative control: change GOOD's window edge in the original, 0x6E7BD4, from 100 to 99.
        control = list(pool.map(check, map(str, traces[-24:]), [(0x6E7BD4, struct.pack("<f", 99.0))] * 24))
    wrong = [r[0] for r in results if r[0]]
    grades = [sum(r[2][g] for r in results) for g in range(4)]
    kinds = set().union(*(r[3] for r in results))
    print(f"{len(results)} plays, {sum(r[1] for r in results)} frames, {sum(r[4] for r in results)} notes, "
          f"miss/good/cool/great {grades}, kinds {sorted(kinds)}")
    print(f"{len(wrong)} plays differ; control: {sum(1 for r in control if r[0])} of {len(control)} noticed the changed constant; "
          f"{time.time() - clock:.0f}s")
    for w in wrong[:12]:
        print("  ", w)
    return int(bool(wrong) or not any(r[0] for r in control))


if __name__ == "__main__":
    raise SystemExit(main())
