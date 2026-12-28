"""Link Play: a recorded play gives the same judging and score again, in every frame.

    python decomp/tests/test_link.py              # some minutes
    python decomp/tests/test_link.py --plays      # only parts 1 to 4
    python decomp/tests/test_link.py --view       # only parts 5 to 7

Build gc471_pc and soft9 first and run `test_whole.py` once, whose plays are used. Never needs a display.

1. The plays of `test_whole.py`, with imperfect input, items and all difficulties, are played in the game and recorded there. A new
   program plays each file. Judge and score, 66 numbers, and the results of all notes have to be the same after every frame. The same
   with the pause menu opened every 400 frames, and with every song begun again once.
2. A player who presses anything goes through whole games, with menus, pauses, items and songs that he leaves. What was recorded meanwhile
   plays the same way too.
3. Controls: a play without one of its presses, one with a press a few frames later, with another item, with another delay of the judge and
   with another chart have to be noticed.
4. Files that were cut off, changed or are none do no harm, and what is left of a play is still right.
5. A play that was made in real time, 60 frames a second, while the computer now and then stands still, plays the same way again. A song
   that is played to its end is kept, one that is begun again is not. A button may be down already when the song begins.
6. Friends beside the song: the own picture has the same pixels as without them, in several windows, with both views and in every layout
   in which it is as large as alone. In an even split everybody has the same size. The pictures of the
   friends, with the same chance for the sparks of hits, are the same whether they go through memory or over the graphics card, and with a graphics card that is late. The planned places
   never overlap, and the own one is as large as without friends.
7. The pause menu, songs begun again, no play at all, a damaged play, a copy that is ended from outside, and a running game that is ended
   from outside: the song goes on, nothing hangs, and no copy is left.
"""
import argparse
import concurrent.futures
import os
import pathlib
import random
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402

EXE = ROOT / "build/Win32/Release/gc471_pc.exe"
HERE = OUT / f"link-{os.getpid()}"
FRAME = 16 + 66 * 4                                                    # bytes of a frame that traceFrame() writes


def run(name, *options, sets=(), exe=None, headless=True, timeout=600, extra=None):
    """Runs the game in a folder of its own. Returns the folder, the exit code and the log."""
    folder = HERE / name
    folder.mkdir(parents=True, exist_ok=True)
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}, **(extra or {}))
    settings = [x for s in (*sets, f"link.trace={folder / 'trace.bin'}") for x in ("--set", s)]
    try:
        code = subprocess.run([str(exe or EXE), *(["--headless"] if headless else []), "--fast", "--profile", str(folder), *settings, *map(str, options)], env=env, cwd=folder,
                              creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS, timeout=timeout).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    return folder, code, (folder / "arcade.log").read_text(errors="replace")


def songs(path):
    """What traceFrame() has written, as [(chart, [frame, ...])] for each song."""
    data = path.read_bytes() if path.exists() else b""
    out, last = [], None
    for at in range(0, len(data) - FRAME + 1, FRAME):
        chart, frame = struct.unpack_from("<2I", data, at)
        if last is None or chart != last[0] or frame != last[1] + 1:
            out.append((chart, []))
        out[-1][1].append(data[at:at + FRAME])
        last = chart, frame
    return out


# ---- the format of plays.hpp once more, to make files that the game does not
def numbers(data, at, count):
    """Some numbers of a stream, and where they end."""
    out = []
    for _ in range(count):
        value = shift = 0
        while True:
            byte = data[at]
            at += 1
            value |= (byte & 127) << shift
            shift += 7
            if byte < 128:
                break
        out.append(value)
    return out, at


def number(value):
    """A number for a stream."""
    out = bytearray()
    while value > 127:
        out.append(value & 127 | 128)
        value >>= 7
    return bytes(out + bytes([value]))


class Play:
    """A play that can be changed."""

    def __init__(self, data):
        """Takes a file apart. Throws when this and the program do not agree about the format."""
        assert data[:5] == b"GCPLH"
        (version, size), at = numbers(data, 5, 2)
        assert version == 1
        body, end = data[at:at + size], at + size
        values, at = numbers(body, 0, 14)
        self.head, self.name = [v >> 1 ^ -(v & 1) for v in values[:11]] + values[11:13], body[at:]
        assert len(self.name) == values[13]
        self.inputs, self.checks, self.end, at, frame = [], [], None, end, 0
        while at < len(data):
            kind, at = data[at:at + 1], at + 1
            if kind == b"I":
                (step, down), at = numbers(data, at, 2)
                frame += step
                self.inputs.append((frame, down))
            elif kind == b"C":
                values, at = numbers(data, at, 3)
                self.checks.append((*values, struct.unpack_from("<I", data, at)[0]))
                at += 4
            elif kind == b"E":
                values, at = numbers(data, at, 7)
                self.end = (*values, data[at])
                assert struct.unpack_from("<I", data, at + 1)[0] == zlib.crc32(data[:at + 1])
                at += 5
            else:
                raise ValueError(kind)

    def bytes(self):
        """The file."""
        body = b"".join(number(v << 1 if v >= 0 else (-v << 1) - 1) for v in self.head[:11]) + b"".join(map(number, (*self.head[11:13], len(self.name)))) + self.name
        out, last = b"GCPLH" + number(1) + number(len(body)) + body, 0
        events = [(f, 1, i) for i, (f, _) in enumerate(self.inputs)] + [(c[0] + 1, 0, i) for i, c in enumerate(self.checks)]
        for _, kind, i in sorted(events):                              # a check comes before the input of the next frame
            if kind:
                frame, down = self.inputs[i]
                out += b"I" + number(frame - last) + number(down)
                last = frame
            else:
                out += b"C" + b"".join(map(number, self.checks[i][:3])) + struct.pack("<I", self.checks[i][3])
        out += b"E" + b"".join(map(number, self.end[:7])) + bytes([self.end[7]])
        return out + struct.pack("<I", zlib.crc32(out))

    def levels(self):
        """What is held in each frame."""
        out, at = [], 0
        for frame, down in self.inputs:
            out += [at] * (frame - len(out))
            at = down
        return out + [at] * (self.end[0] + 2 - len(out))

    def hold(self, levels):
        """Sets what is held in each frame."""
        self.inputs = [(f, v) for f, v in enumerate(levels) if v != (levels[f - 1] if f else 0)]


def kept(folder, more=1):
    """The plays that a run has recorded, in their order. Those that were left before their first frame are of no use."""
    files = sorted((folder / "plays").glob("*.gcplay"), key=lambda p: int(p.stem.split("-")[-1]))
    return [f for f in files if Play(f.read_bytes()).end[0] > more]


def watch(name, files, **more):
    """Has a new program play files. Returns its songs, the exit code and the log."""
    folder = HERE / name
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "plays.txt").write_text("\n".join(pathlib.Path(f).as_posix() for f in files), encoding="utf-8")
    folder, code, log = run(name, "--watch", folder / "plays.txt", **more)
    return songs(folder / "trace.bin"), code, log


def compare(made, again):
    """Compares songs in their order. Returns frames, frames that differ, and songs of which some are missing."""
    frames = wrong = short = 0
    for (chart, one), (other, two) in zip(made, again):
        same = min(len(one), len(two))
        frames += same
        wrong += sum(a != b for a, b in zip(one, two)) if chart == other else same
        short += len(two) < len(one)
    return frames, wrong, short + abs(len(made) - len(again))


def song(chart, end):
    """Options and settings for a run that begins with this chart, "song:difficulty", without the menus."""
    return ("--quick", "--free", 9), ("courses.always=1", f"course.own-1={chart} {chart} |x", "test.seed=471", f"test.end={end}")


def presses(seed):
    """Options for presses at any time, of any length."""
    dice = random.Random(seed)
    return [x for _ in range(60) for x in ("--repeat", f"CGameMainTask+{dice.randrange(200, 2500)}-60000:{dice.randrange(30, 400)}:{1 << dice.randrange(10)}")]


def left_over():
    """Copies of this test that still run, as their process numbers."""
    ask = f"Get-CimInstance Win32_Process -Filter \"Name='gc471_pc.exe'\" | ? {{ $_.CommandLine -match '--copy' -and $_.CommandLine -match '{HERE.name}[^0-9]' }} | % {{ \"$($_.ProcessId) $($_.CommandLine)\" }}"
    out = subprocess.run(["powershell", "-NoProfile", "-c", ask], capture_output=True, text=True, timeout=120).stdout
    return [(int(line.split(" ", 1)[0]), line) for line in out.splitlines() if line.strip()]


def in_real_time(expect):
    """Part 5."""
    def one(seed):
        """Plays in real time and records it, and plays the file."""
        folder = HERE / f"clock-{seed}"
        start, sets = song("411:2", 1500)
        # Without --fast, so the clock is the real one.
        folder.mkdir(parents=True)
        env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
        settings = [x for s in (*sets, "link.record=1", "link.keep=1", f"link.trace={folder / 'trace.bin'}", "link.stall=97") for x in ("--set", s)]
        clock = time.time()
        code = subprocess.run([str(EXE), "--headless", "--profile", str(folder), *settings, *map(str, start), *presses(seed)], env=env, cwd=folder, timeout=300).returncode
        took = time.time() - clock
        files = kept(folder)
        again, code_, log = watch(f"clock-{seed}-again", files)
        points = sum(Play(f.read_bytes()).end[1] for f in files)
        return code == code_ == 0 and took > 20, compare([s for s in songs(folder / "trace.bin") if len(s[1]) > 1], again), points, len(files)
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = list(pool.map(one, range(3)))
    frames, wrong, short = (sum(r[1][i] for r in ran) for i in range(3))
    expect(all(r[0] and r[2] and r[3] for r in ran) and frames > 4000 and not wrong and not short,
           f"in real time, with a computer that stands still now and then: {frames} frames, {wrong} differ, {short} plays are not complete")
    # As a player has it, without the setting for tests that keeps everything.
    start, sets = song("411:2", 0)
    folder, code, log = run("kept", *start, "--restart", 400, "--frames", 14000, *presses(4), sets=(*sets, "link.record=1"))
    files = list((folder / "plays").glob("*.gcplay"))
    whole = [s for s in songs(folder / "trace.bin") if len(s[1]) > 2000]
    again, code_, _ = watch("kept-again", files)
    frames, wrong, short = compare(whole[:1], again)
    expect(code == code_ == 0 and "The player leaves song" in log and len(files) == 1 and len(whole) >= 1 and frames > 2000 and not wrong and not short,
           f"of songs that were begun again and one that was finished {len(files)} is kept, {frames} frames, {wrong} differ")


def held_button(expect):
    """Part 5: a button that is down already when the song begins, and the rare moment in which the game takes it for one that was down before."""
    for ring in (0, 1):
        start, sets = song("411:1", 900)
        folder, code, _ = run(f"held-{ring}", *start, *presses(6), sets=(*sets, "test.play=3", f"test.ring={ring}", "link.record=1", "link.keep=1"))
        files = kept(folder)
        first = [Play(f.read_bytes()).inputs[0] for f in files]
        again, code_, _ = watch(f"held-{ring}-again", files)
        made = [s for s in songs(folder / "trace.bin") if len(s[1]) > 1]
        frames, wrong, short = compare(made, again)
        taps = struct.unpack_from("<i", made[0][1][0], 16 + 42 * 4)[0] if made else None  # free taps of the left booster in the first frame
        expect(code == code_ == 0 and len(first) == 1 and first[0][0] == 1 - ring and first[0][1] & 16 and frames > 800 and not wrong and not short and taps == 1 - ring,
               f"a button that is down when the song begins, which counts as {'held' if ring else 'pressed'}: {frames} frames, {wrong} differ, {taps} free taps in the first")


def views(expect):
    """Parts 6 and 7."""
    exe = HERE / "exe/gc471_pc.exe"
    exe.parent.mkdir(parents=True)
    shutil.copy2(EXE, exe)
    shutil.copy2(ROOT / "build/Win32/soft9/Release/d3d9.dll", exe.parent)
    start, sets = song("411:2", 1500)

    def make(seed):
        """A play of the song."""
        folder, _, _ = run(f"make-{seed}", *start, *presses(seed), sets=(*sets, "link.record=1", "link.keep=1"))
        return max(kept(folder), key=lambda f: f.stat().st_size)
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        plays = list(pool.map(make, (1, 2, 3)))

    def show(name, window, *more, options=(), end=900, extra=None, every=100):
        """Runs the song with the window's pictures. Returns them and the rest of run()."""
        start_, sets_ = song("411:2", end)
        folder = HERE / name
        (folder / "p").mkdir(parents=True)
        folder, code, log = run(name, *start_, "--shots", every, folder / "p", *options, headless=False, exe=exe, timeout=1200, extra=extra,
                                sets=(*sets_, "test.play=1", "test.shots=1", "picture.wide=1", f"wide.width={window[0]}", f"wide.height={window[1]}",
                                      "link.files=" + "|".join(p.as_posix() for p in plays), *more))
        return {p.name: np.asarray(Image.open(p).convert("RGB")).astype(int) for p in sorted((folder / "p").glob("*-wide.bmp"))}, code, log
    log = run("layout", "--pace")[2]
    places = {}
    planned = {}
    for line in re.findall(r"Layout: (.*)", log):
        head, *rest = line.split(" | ")
        (how, right, w, h, n), own = map(int, head.split(":")[0].split()), tuple(map(int, head.split(":")[1].split()))
        planned[how, right, w, h, n] = own, [tuple(map(int, r.split())) for r in rest]
        if not how and not right:
            places[w, h, n] = planned[how, right, w, h, n]

    def apart(a, b):
        """Whether two places do not touch each other."""
        return a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1]
    good = 0
    for (w, h, n), (own, others) in places.items():
        all_ = [own, *others]
        size = min(w / 720, h / 1280)
        good += (abs(own[2] - own[0] - 720 * size) < 2 and abs(own[3] - own[1] - 1280 * size) < 2 and len(others) in (0, n)
                 and all(0 <= p[0] < p[2] <= w and 0 <= p[1] < p[3] <= h for p in all_) and all(apart(a, b) for i, a in enumerate(all_) for b in all_[:i]))
    expect(len(places) == 27 and good == 27 and sum(bool(o) for _, o in places.values()) > 18,
           f"places: in {good} of {len(places)} windows the own picture is as large as ever and nobody lies on another; {sum(bool(o) for _, o in places.values())} have room for friends")

    def fine(how, right, w, h, n):
        """Whether a layout keeps what it promises."""
        own, others = planned[how, right, w, h, n]
        all_, alone = [own, *others], min(w / 720, h / 1280) * 1280
        size = [(r[2] - r[0], r[3] - r[1]) for r in all_]
        if not (all(0 <= p[0] < p[2] <= w and 0 <= p[1] < p[3] <= h for p in all_) and all(apart(a, b) for i, a in enumerate(all_) for b in all_[:i])
                and all(abs(a / b - 9 / 16) < .01 for a, b in size) and len(others) in (0, n)):
            return False
        seen = planned[how, 0, w, h, n]                                # the other side is the same in a mirror
        if right and others and [(w - r[2], r[1], w - r[0], r[3]) for r in all_] != [seen[0], *seen[1]]:
            return False
        if not others or (how and planned[how, right, w, h, n] == planned[0, right, w, h, n]):
            return how == 0 or max(w / 720, h / 1280) * 720 < 4 * w     # no room, or the usual layout stands in
        middle = (own[0] + own[2]) / 2
        if how == 1:                                                   # alike, and with two each in its own half
            half = w / 4 if not right else w * 3 / 4
            return len(set(size)) == 1 and size[0][1] <= alone + 1 and (n > 1 or w < h or (abs(middle - half) < 2 and abs((others[0][0] + others[0][2]) / 2 - (w - half)) < 2))
        if how == 2:                                                   # as large as alone, the others clearly smaller and all on one side
            return abs(size[0][1] - alone) < 2 and all(s[1] < alone * .63 for s in size[1:]) and all((r[0] >= own[2]) != bool(right) for r in others)
        if how == 3:                                                   # just where it is alone
            return abs(size[0][1] - alone) < 2 and abs(middle - w / 2) < 2 and all(s[1] < alone * .47 for s in size[1:]) and len({r[0] for r in others}) == 1
        return abs(size[0][1] - alone) < 2
    good = {how: [k for k in planned if k[0] == how and fine(*k)] for how in range(4)}
    expect(len(planned) == 4 * 2 * 27 and all(len(g) == 54 for g in good.values()), f"layouts: {[len(g) for g in good.values()]} of 54 plans each are as they promise, on both sides")
    own_way = {how: sum(planned[k][0] != planned[(0, *k[1:])][0] or planned[k][1] != planned[(0, *k[1:])][1] for k in planned if k[0] == how) for how in (1, 2, 3)}
    expect(all(v > 24 for v in own_way.values()), f"and they are layouts of their own in {list(own_way.values())} of 54")

    big, usual = (3440, 1440), (1920, 1080)
    over = {"SOFT9_EX": "1"}
    jobs = {"off": (big,), "one": (big, "link.play=1"), "three": (big, "link.play=1", "link.friends=3"), "rival": (big, "link.play=1", "link.view=1", "link.friends=3"),
            "usual-off": (usual,), "usual-two": (usual, "link.play=1", "link.friends=2"),
            "even-two": (usual, "link.play=1", "link.layout2=1"), "even-four": (usual, "link.play=1", "link.friends=3", "link.layout4=1"),
            "large": (usual, "link.play=1", "link.friends=3", "link.layout4=2", "link.side=1"), "column": (usual, "link.play=1", "link.friends=3", "link.layout4=3"),
            "card": (big, "link.play=1", "link.friends=3", "picture.modern=1", over), "late": (big, "link.play=1", "link.friends=3", "picture.modern=1", dict(over, SOFT9_LATE="3"))}

    def job(name):
        """One of them."""
        window, *more = jobs[name]
        extra = more.pop() if more and isinstance(more[-1], dict) else None
        return show("view-" + name, window, "link.wait=1", *more, extra=extra)
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(jobs, pool.map(job, jobs)))

    def cut(name, place):
        """A part of all pictures of a run."""
        return {k: v[place[1]:place[3], place[0]:place[2]] for k, v in ran[name][0].items()}

    def same(a, b):
        """How many pictures are the same, and of how many."""
        return sum(np.array_equal(a[k], b[k]) for k in a if k in b), len(a)
    middle, wide = places[*big, 1][0], places[*big, 3][0]
    for name, off, place, before in (("one", "off", middle, middle), ("three", "off", wide, middle), ("rival", "off", middle, middle),
                                     ("usual-two", "usual-off", places[*usual, 2][0], places[*usual, 1][0]), ("card", "off", wide, middle)):
        equal, count = same(cut(off, before), cut(name, place))
        shown = re.findall(r"Friend \d: (\d+) different pictures.*; (\d+) checks were wrong", ran[name][2])
        want = 0 if name == "rival" else {"one": 1, "usual-two": 2}.get(name, 3)
        beside = sum(not np.array_equal(ran[off][0][k], v) for k, v in ran[name][0].items() if k in ran[off][0])
        expect(ran[name][1] == ran[off][1] == 0 and count > 6 and equal == count and len(shown) == want and all(int(a) > 5 and b == "0" for a, b in shown) and (beside > 5 or name in ("three", "card")),
               f"{name}: the own picture is the same in {equal} of {count}; {len(shown)} friends with {[int(a) for a, _ in shown]} pictures, and none of their checks is wrong")
    for name, plan, n in (("even-two", (1, 0), 1), ("large", (2, 1), 3), ("column", (3, 0), 3)):
        equal, count = same(cut("usual-off", places[*usual, 1][0]), cut(name, planned[*plan, *usual, n][0]))
        shown = re.findall(r"Friend \d: (\d+) different pictures.*; (\d+) checks were wrong", ran[name][2])
        expect(ran[name][1] == 0 and count > 6 and equal == count and len(shown) == n and all(int(a) > 5 and b == "0" for a, b in shown), f"{name}: the own picture is the same in {equal} of {count}, with {len(shown)} friends")
    # In a split for four it is smaller. Compared with the one alone, made as small.
    own, others = planned[1, 0, *usual, 3]
    alike = []
    for k, v in cut("usual-off", places[*usual, 1][0]).items():
        less = np.asarray(Image.fromarray(v.astype("uint8")).resize((own[2] - own[0], own[3] - own[1]), Image.BILINEAR)).astype(float)
        now = ran["even-four"][0][k][own[1]:own[3], own[0]:own[2]].astype(float)
        if less.std() > 5:
            alike.append(np.corrcoef(less.ravel(), now.ravel())[0, 1])
    expect(ran["even-four"][1] == 0 and len(alike) > 4 and min(alike) > .9, f"even-four: the own picture is the usual one, smaller: alike to {min(alike or [0]):.3f} at least")
    for name in ("card", "late"):
        results = [same(cut("three", p), cut(name, p)) for p in places[*big, 3][1]]
        expect(ran[name][1] == 0 and all(a == b > 6 for a, b in results) and "over the graphics card" in (HERE / f"view-{name}/link/1/arcade.log").read_text(errors="replace"),
               f"pictures of friends, through memory and {'over the graphics card' if name == 'card' else 'over a graphics card that is late'}: the same in {[a for a, _ in results]} of {results[0][1]}")
    one, two = places[*big, 3][1][:2]
    equal, count = same(cut("three", one), cut("three", two))
    expect(equal < count / 2, f"control: the pictures of two friends with other plays are not the same: {equal} of {count} are")

    # ---- 7
    spoiled = bytearray(plays[0].read_bytes())
    spoiled[900] ^= 4
    (HERE / "spoiled.gcplay").write_bytes(spoiled)
    wait = "link.wait=1"

    def rough(name):
        """A song in which something goes wrong. The game has to get to its end, and says how the friend's play went."""
        if name.startswith("ended"):
            found = []

            def end():
                """Ends the copy, or the running game, in the middle of the song."""
                log_ = HERE / f"rough-{name}/link/1/arcade.log"
                for _ in range(6000):
                    if log_.exists() and "go through memory" in log_.read_text(errors="replace"):
                        break
                    time.sleep(.02)
                time.sleep(1)
                ask = f"Get-CimInstance Win32_Process -Filter \"Name='gc471_pc.exe'\" | ? {{ $_.CommandLine -match '{HERE.name}[^0-9]' -and $_.CommandLine -match 'rough-{name}' -and $_.CommandLine {'-match' if name == 'ended-copy' else '-notmatch'} '--copy' }} | % {{ Stop-Process -Id $_.ProcessId -Force; $_.ProcessId }}"
                found.extend(subprocess.run(["powershell", "-NoProfile", "-c", ask], capture_output=True, text=True).stdout.split())
            with concurrent.futures.ThreadPoolExecutor(1) as other:
                ending = other.submit(end)
                _, code, log_ = show("rough-" + name, usual, "link.play=1", end=3000)
                ending.result()
            return code, log_, found
        more = {"pause": ((wait,), ("--holds", 200)), "restart": ((wait,), ("--restart", 400)), "nobody": ((wait, "link.files="), ()),
                "spoiled": ((f"link.files={(HERE / 'spoiled.gcplay').as_posix()}",), ())}[name]
        _, code, log_ = show("rough-" + name, usual, "link.play=1", *more[0], options=more[1])
        return code, log_, None
    names = ("pause", "restart", "nobody", "spoiled", "ended-copy", "ended-host")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran_ = dict(zip(names, pool.map(rough, names)))
    for name, (code, log_, found) in ran_.items():
        wrong = re.findall(r"Friend 1: (\d+) different pictures.*; (\d+) checks were wrong", log_)
        ends = log_.rstrip().endswith("Ended")
        orders = log_.count("Link: song")
        # So few pictures of the window had no friend: the first ones of each song, because he is shown ten frames later.
        none = [int(n) for n in re.findall(r"Friend 1: .* (\d+) times none", log_)]
        shown = int(wrong[0][0]) if wrong else 0
        good = {"pause": lambda: ends and code == 0 and "Pause in song" in log_ and wrong[0][1] == "0" and shown > 4, "restart": lambda: ends and code == 0 and orders > 1 and wrong[0][1] == "0" and shown > 6 and none[0] <= orders,
                "nobody": lambda: ends and code == 0 and "the demo player" in log_ and wrong[0][1] == "0", "spoiled": lambda: ends and code == 0,
                "ended-copy": lambda: ends and code == 0 and len(found) == 1, "ended-host": lambda: not ends and code != 0 and len(found) == 1}[name]()
        expect(good, f"{name}: exit code {code}, {orders} songs with friends" + (f", {shown} pictures of the friend, {none[0]} times none, {wrong[0][1]} checks wrong" if wrong else "") + (f", ended {len(found)}" if found is not None else ""))
    time.sleep(2)
    left = left_over()
    expect(not left, f"{len(left)} copies are left over")


def main():
    """Runs the test. Exit code 1 with a fault."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--plays", action="store_true")
    parser.add_argument("--view", action="store_true")
    parser.add_argument("--exe", default=str(EXE))
    a = parser.parse_args()
    globals()["EXE"] = pathlib.Path(a.exe)
    clock, faults = time.time(), 0

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    def finish():
        """Says how it went."""
        print(f"{faults} faults; {time.time() - clock:.0f}s")
        if not faults:
            shutil.rmtree(HERE)
        return int(bool(faults))
    if not a.plays:
        in_real_time(expect)
        held_button(expect)
        views(expect)
    if a.view:
        return finish()
    traces = sorted((OUT / "traces").glob("*.trace"), key=lambda t: -t.stat().st_size)
    if not traces:
        raise SystemExit("Run test_whole.py without options first")
    record = ("link.record=1", "link.keep=1")
    parts = 8

    # ---- 1
    def whole(job):
        """Plays some of the plays of test_whole.py and records them, and then plays the files."""
        kind, part, more = job
        name = f"{kind}-{part}"
        folder = HERE / name
        (folder / "out").mkdir(parents=True)
        (folder / "list.txt").write_text("\n".join(map(str, traces[part::parts])))
        folder, code, _ = run(name, "--free", 99, "--replay", folder / "list.txt", folder / "out", *more, sets=record)
        files = kept(folder)
        again, code_, log = watch(name + "-again", files)
        made = songs(folder / "trace.bin")
        sizes = [f.stat().st_size for f in files]
        checks = [int(n) for n in re.findall(r"Copy: \d+ songs, (\d+) checks right, (\d+) wrong", log)[0]] if "Copy:" in log else [0, 1]
        return code == code_ == 0, made, again, checks, sizes, files
    kinds = {"plain": (), "pauses": ("--holds", 400), "restarts": ("--restart", 700)}
    jobs = [(kind, part, more) for kind, more in kinds.items() for part in range(parts)]
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        ran = dict(zip([(j[0], j[1]) for j in jobs], pool.map(whole, jobs)))
    for kind in kinds:
        mine = [ran[kind, part] for part in range(parts)]
        by_chart = []
        for _, made, again, *_ in mine:                                # the watcher plays each to the end of its chart, so its songs are found by the file
            by_chart.append(compare([s for s in made if len(s[1]) > 1], [s for s in again if len(s[1]) > 1]))
        frames, wrong, short = (sum(x[i] for x in by_chart) for i in range(3))
        right, bad = (sum(m[3][i] for m in mine) for i in range(2))
        count = sum(len(m[1]) for m in mine)
        sizes = [s for m in mine for s in m[4] if s > 200]
        expect(all(m[0] for m in mine) and frames > 250000 and not wrong and not short and right > 8000 and not bad,
               f"{kind}: {count} plays, {frames} frames, {wrong} differ, {short} plays are not complete; {right} checks in the files are right, {bad} wrong; "
               f"{sum(sizes) / len(sizes):.0f} bytes a play, {max(sizes)} at most")

    # ---- 2
    def wild(seed):
        """Whole games of a player who presses anything."""
        folder, code, log = run(f"wild-{seed}", "--wild", seed, "--frames", 90000, sets=record)
        files = kept(folder, 5)
        again, code_, _ = watch(f"wild-{seed}-again", files)
        items = {Play(f.read_bytes()).head[2] for f in files}
        # One kind of this player has the game's judge play by itself from the fifth frame on. Those songs are not kept.
        made = [s for s in songs(folder / "trace.bin") if len(s[1]) > 5]
        return code == code_ == 0, made, again, log.count("Pause in song"), items, files
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        mine = list(pool.map(wild, range(1, 13)))
    results = [compare(m[1], [s for s in m[2] if len(s[1]) > 5]) for m in mine]
    frames, wrong, short = (sum(x[i] for x in results) for i in range(3))
    expect(all(m[0] for m in mine) and frames > 100000 and not wrong and not short,
           f"anything pressed: {sum(len(m[1]) for m in mine)} songs in whole games, {frames} frames, {wrong} differ, {short} songs are not complete; "
           f"{sum(m[3] for m in mine)} pauses, {len(set().union(*(m[4] for m in mine)))} items")

    # ---- 3
    plain = [f for part in range(parts) for f in ran["plain", part][5] if f.stat().st_size > 3000][:16]
    folder = HERE / "changed"
    folder.mkdir()
    dice = random.Random(471)

    def without(play):
        """One press less, of those that last at least a moment, in the middle."""
        levels = play.levels()
        starts = [f for f in range(len(levels) // 4, len(levels) * 3 // 4) if levels[f] and not levels[f - 1]]
        f = starts[len(starts) // 2]
        while levels[f]:
            levels[f] = 0
            f += 1
        play.hold(levels)

    def later(play):
        """All presses of a second come five frames later."""
        levels = play.levels()
        f = len(levels) // 2
        levels[f:f + 65] = [levels[f]] * 5 + levels[f:f + 60]
        play.hold(levels)

    def item(play):
        """Played with JUST, which counts GREAT only."""
        play.head[2] = 9 if play.head[2] != 9 else 0

    def delay(play):
        """The judge is set to somebody who sees everything 50 ms late."""
        play.head[10] -= 50

    def chart(play):
        """Recorded on another chart."""
        play.head[11] ^= 1

    def nothing(play):
        """Taken apart and put together again."""
    changes = (nothing, without, later, item, delay, chart)
    for change in changes:
        for k, f in enumerate(plain):
            play = Play(f.read_bytes())
            change(play)
            (folder / f"{change.__name__}-{k:02}.gcplay").write_bytes(play.bytes())
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        ran_ = dict(zip(changes, pool.map(lambda c: watch(f"changed-{c.__name__}", sorted(folder.glob(f"{c.__name__}-*.gcplay"))), changes)))
    for change, (_, code, log) in ran_.items():
        noticed = len(re.findall(r"Played: \d+ checks right, [1-9]\d* wrong", log))
        ended = len(re.findall(r"Played: ", log))
        want = 0 if change is nothing else len(plain)
        expect(code == 0 and ended == len(plain) and noticed == want, f"control: {change.__doc__.rstrip('.').lower()}: noticed in {noticed} of {ended} plays")

    # ---- 4
    spoiled = HERE / "spoiled"
    spoiled.mkdir()
    whole_ = plain[0].read_bytes()
    for k in range(12):
        (spoiled / f"cut-{k:02}.gcplay").write_bytes(whole_[:dice.randrange(60, len(whole_) - 1)])
    for k in range(40):
        data = bytearray(whole_)
        for _ in range(1 + k % 3):
            data[dice.randrange(len(data))] ^= 1 << dice.randrange(8)
        (spoiled / f"turned-{k:02}.gcplay").write_bytes(data)
    for name, data in (("empty", b""), ("letters", b"no play at all" * 50), ("noise", bytes(dice.randrange(256) for _ in range(5000))), ("head", whole_[:15]),
                       ("mark", whole_[:4]), ("song", b"GCPLH\x01" + bytes([16, 0xFE, 0xFF, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0]))):
        (spoiled / f"other-{name}.gcplay").write_bytes(data)
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        cut, turned, other = pool.map(lambda n: watch(f"spoiled-{n}", sorted(spoiled.glob(f"{n}-*.gcplay"))), ("cut", "turned", "other"))
    first = songs(HERE / "plain-0/trace.bin")[0]
    held = [min(len(s[1]), 1 << 30) for s in cut[0]]
    # Up to the last thing that the file still says, everything is right.
    fine = []
    for (chart_, frames_), f in zip(cut[0], sorted(spoiled.glob("cut-*.gcplay"))):
        reach = 0
        data = f.read_bytes()
        for at in range(len(data), 0, -1):
            try:
                reach = Play(data[:at] + b"E" + bytes(8) + struct.pack("<I", zlib.crc32(data[:at] + b"E" + bytes(8)))).inputs[-1][0]
                break
            except (AssertionError, ValueError, IndexError, struct.error):
                continue
        fine.append(chart_ == first[0] and frames_[:reach - 1] == first[1][:reach - 1])
    expect(cut[1] == 0 and len(cut[0]) == 12 and all(fine), f"cut off: {sum(fine)} of 12 plays are right as far as they go")
    refused = len(re.findall(r"is no play|cannot be played", turned[2]))
    noticed = len(re.findall(r"Played: \d+ checks right, [1-9]\d* wrong", turned[2]))
    expect(turned[1] == 0 and turned[2].rstrip().endswith("Ended"), f"turned bits: 40 files do no harm, {refused} are refused, {noticed} go another way and are noticed, the rest was played as far as it made sense")
    expect(other[1] == 0 and other[2].rstrip().endswith("Ended") and len(re.findall(r"is no play|cannot be played", other[2])) == 6, "six files that are no plays are refused")
    return finish()


if __name__ == "__main__":
    sys.exit(main())
