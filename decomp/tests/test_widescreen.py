"""The PC edition's wide picture: what is beside a song, and that the game's own picture stays as it is.

    cmake --build --preset Win32 --target gc471_pc soft9
    python decomp/tests/test_widescreen.py             # twelve minutes
    python decomp/tests/test_widescreen.py --songs     # only parts 1 to 3
    python decomp/tests/test_widescreen.py --windows   # only parts 4 to 6

Run test_pc.py first, whose card this uses. Draws with the software renderer `soft9`, frame by frame of the song.

1. The same: with the wide picture, the game's place in the window shows exactly what the window shows without it, in
   every pixel, at the same frames of the same charts with the same input. At 1, 2 and 3 times the size and between two
   frames of the game. A control moves it by one pixel, which has to be noticed.
2. Beside it there is only scenery: the pixels there are those of a picture that is drawn without the game's one, and they
   stay the same when the player presses nothing, apart from the sparks, which fall by chance. A control draws notes there, which has to be noticed.
3. No seam: right inside of the edge the scenery that is drawn for the sides is what the game shows, except where track,
   notes or display are.
4. A song that is held keeps its sides, and after it was left nothing of it stays.
5. A minimized window does not fill the memory. The notes of the frames that nobody sees have to be thrown away.
6. Windows of all kinds: the game is as large as before and in the middle. Where there is no room, nothing changes.
"""
import concurrent.futures
import ctypes
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time
from ctypes import wintypes

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402

HERE = OUT / f"wide-{os.getpid()}"
BUILD = ROOT / "build/Win32"
SIZE = (1720, 720)
# Song and difficulty: rays and sparks, wire and rotations, a floor, a city, fast cuts, many models, 9 colors.
CHARTS = ["65:0", "411:2", "889:2", "438:2", "453:2", "500:2", "726:2"]


def pixels(path):
    """A picture as numbers."""
    with Image.open(path) as image:
        return np.asarray(image.convert("RGB")).astype(np.int16)


def place(width, height):
    """The game's place in a window: left, top, right, bottom."""
    w, h = min(width, height * 720 // 1280), min(height, width * 1280 // 720)
    return (width - w) // 2, (height - h) // 2, (width - w) // 2 + w, (height - h) // 2 + h


def run(name, chart, *settings, size=SIZE, last=3500, every=433, extra=(), frames=60000):
    """One run of the program, with pictures at fixed frames of the song. Returns their folder and the log."""
    folder = HERE / name
    folder.mkdir(parents=True)
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    lines = ["courses.always=1", f"course.own-1={chart} {chart} |x", "test.seed=471", f"wide.width={size[0]}", f"wide.height={size[1]}",
             f"test.end={last}", f"wide.folder={(folder / 'p').as_posix()}", *settings]
    if not any(s.startswith("test.play") for s in settings):
        lines.append("test.play=1")
    if "test.shots=0" not in settings:
        lines.append("test.shots=1")
    (folder / "pc.ini").write_text("\n".join(lines) + "\n")
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    code = subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--quick", "--free", "9", "--profile", str(folder), "--frames", str(frames),
                           "--shots", str(every), str(folder / "p"), *extra], env=env, cwd=folder, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS).returncode
    log = (folder / "arcade.log").read_text(errors="replace")
    if code or "does not work" in log or "Failed" in log or not log.rstrip().endswith("Ended"):
        raise SystemExit(f"{name}: exit {code}, see {folder / 'arcade.log'}")
    for p in (folder / "p").glob("000000*"):       # nothing is drawn yet, or the song has just begun again
        p.unlink()
    return folder / "p", log


def center(picture):
    """The game's place in a picture of the window."""
    left, top, right, bottom = place(picture.shape[1], picture.shape[0])
    return picture[top:bottom, left:right]


def beside(picture):
    """What is left and right of it, side by side."""
    left, _, right, _ = place(picture.shape[1], picture.shape[0])
    return np.concatenate((picture[:, :left], picture[:, right:]), 1)


def songs(expect):
    """Parts 1 to 3."""
    jobs = {}
    for n, chart in enumerate(CHARTS):
        # The same chart with and without the wide picture. The kinds of pictures take turns.
        kind = (["picture.smooth=1"], ["picture.scale=2"], ["picture.smooth=1", "picture.phase=60"], ["picture.scale=3", "picture.smooth=1"], [])[n % 5]
        name = chart.replace(":", "-")
        jobs[f"usual-{name}"] = (chart, *kind)
        jobs[f"wide-{name}"] = (chart, *kind, "picture.wide=1", "wide.check=1")
        jobs[f"idle-{name}"] = (chart, *kind, "picture.wide=1", "wide.check=1", "test.play=2")
    first = CHARTS[0].replace(":", "-")
    jobs["shifted"] = (CHARTS[0], "picture.smooth=1", "picture.wide=1", "wide.shift=1")
    jobs["leaking"] = (CHARTS[1], "picture.scale=2", "picture.wide=1", "wide.check=1", "wide.leak=1")
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        ran = dict(zip(jobs, pool.map(lambda k: run(k, *jobs[k]), jobs)))
    frames = {k: {int(p.name[:6]) for p in ran[k][0].glob("*-wide.bmp")} for k in ran}

    def differ(a, b, part_a, part_b=None):
        """Frames in which two pictures differ, of those that both runs have, and the number of those."""
        both = sorted({int(p.name[:6]) for p in a.glob(f"*-{part_a[0]}.bmp")} & {int(p.name[:6]) for p in b.glob(f"*-{part_b[0]}.bmp")})
        return [f for f in both if not np.array_equal(part_a[1](pixels(a / f"{f:06d}-{part_a[0]}.bmp")), part_b[1](pixels(b / f"{f:06d}-{part_b[0]}.bmp")))], len(both)

    for chart in CHARTS:
        name = chart.replace(":", "-")
        usual, wide, idle = ran[f"usual-{name}"][0], ran[f"wide-{name}"][0], ran[f"idle-{name}"][0]
        odd, many = differ(usual, wide, ("usual", lambda p: p), ("wide", center))
        lit = sum(pixels(p).max() > 0 for p in usual.glob("*-usual.bmp"))
        expect(many > 4 and not odd and lit > 4, f"{chart}: the game's picture is the same in {many - len(odd)} of {many} pictures {odd or ''}")
        odd, many = differ(wide, wide, ("scene", beside), ("wide", beside))
        other, more = differ(idle, wide, ("calm", beside), ("calm", beside))
        notes = [f for f in sorted(frames[f"wide-{name}"]) if beside(pixels(wide / f"{f:06d}-front.bmp")).max() > 40]
        expect(many > 4 and not odd and more > 4 and not other, f"{chart}: only scenery beside it in {many - len(odd)} of {many}, the same without any input in "
                                                               f"{more - len(other)} of {more}; in {len(notes)} track or notes go on there {odd or ''}{other or ''}")
        seams = []
        left, _, right, _ = place(*SIZE)
        for f in sorted(frames[f"wide-{name}"]):
            shown, scene, front = (pixels(wide / f"{f:06d}-{k}.bmp") for k in ("wide", "scene", "front"))
            for a, b in ((left + 1, left + 5), (right - 5, right - 1)):
                free = front[:, a:b].max((1, 2)) < 8            # rows without track, notes or display
                if free.sum() > 200:
                    # An upright edge may fall on either side of a pixel, so one pixel to the left or right counts too.
                    near = np.stack([scene[free, a + x:b + x] for x in (-1, 0, 1)])
                    odd_ = np.maximum(shown[free, a:b] - near.max(0), near.min(0) - shown[free, a:b])
                    seams.append((odd_.max(2) > 24).mean())
        expect(len(seams) > 8 and np.median(seams) < .01 and max(seams) < .1, f"{chart}: no seam, {np.median(seams):.4f} of the pixels at the edge differ, {max(seams):.3f} at most")
    odd, many = differ(ran[f"usual-{first}"][0], ran["shifted"][0], ("usual", lambda p: p), ("wide", center))
    expect(many > 4 and len(odd) == many, f"control: a picture that is off by one pixel is noticed in {len(odd)} of {many}")
    odd, many = differ(ran["leaking"][0], ran["leaking"][0], ("scene", beside), ("wide", beside))
    expect(many > 4 and len(odd) > many // 2, f"control: notes beside the picture are noticed in {len(odd)} of {many}")
    logs = [ran[f"wide-{c.replace(':', '-')}"][1] for c in CHARTS]
    drawn = [re.search(r"Beside the songs: (\d+) pictures, (\d+) models each", log) for log in logs]
    expect(all(d and int(d[1]) > 4 for d in drawn), f"the wide picture really ran: {', '.join(d[1] + ' with ' + d[2] + ' models' for d in drawn if d)}")


def held(expect):
    """Part 4."""
    jobs = {"paused": ("65:0", ["--repeat", "CGameMainTask+600-603:90000:1024"], 5200), "left": ("65:0", ["--leave", "900"], 5200)}

    def go(name):
        """One run, with pictures at fixed frames of the program."""
        chart, extra, frames = jobs[name]
        return run(name, chart, "picture.wide=1", "test.shots=0", last=0, every=40, extra=extra, frames=frames)
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        ran = dict(zip(jobs, pool.map(go, jobs)))
    folder, log = ran["paused"]
    began = int(re.search(r"^ *(\d+) Pause in song", log, re.M)[1])
    shots = {int(p.name[:6]): p for p in sorted(folder.glob("*-wide.bmp"))}
    running = [pixels(p) for f, p in shots.items() if began - 200 < f < began]
    still = [pixels(p) for f, p in shots.items() if f > began + 20]
    expect(len(still) > 5 and all(np.array_equal(beside(p), beside(still[0])) for p in still) and beside(still[0]).max() > 20,
           f"held: the sides stand still in {len(still)} pictures")
    # The menu darkens the game's picture by 35 percent, and the sides with it.
    expect(np.abs(beside(running[-1]) * .65 - beside(still[0])).mean() < 8, "held: they show the song as it was, as dark as the game's picture")
    folder, log = ran["left"]
    end = int(re.search(r"^ *(\d+) End CGameMainTask", log, re.M)[1])
    shots = {int(p.name[:6]): p for p in sorted(folder.glob("*-wide.bmp"))}
    before = beside(pixels(shots[max(f for f in shots if f < end - 5)]))
    after = [beside(pixels(p)) for f, p in shots.items() if f > end + 5]
    expect(len(after) > 5 and all(np.abs(p - before).mean() > 12 for p in after), f"left: nothing of the song stays in {len(after)} pictures after it")


def minimized(expect):
    """Part 5: the memory of the program before and 15 seconds after its window was minimized in the song list."""
    user, psapi = ctypes.windll.user32, ctypes.windll.psapi

    class Counters(ctypes.Structure):
        """PROCESS_MEMORY_COUNTERS_EX of Windows."""
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + [(f"n{i}", ctypes.c_size_t) for i in range(8)] + [("private", ctypes.c_size_t)]

    def memory(process):
        """Its private memory in MB."""
        c = Counters(ctypes.sizeof(Counters))
        psapi.GetProcessMemoryInfo(wintypes.HANDLE(int(process._handle)), ctypes.byref(c), c.cb)
        return c.private / 2**20

    def window(process):
        """The game's window."""
        found = []

        @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        def each(handle, _):
            """Looks at one window of the desktop."""
            owner, name = wintypes.DWORD(), ctypes.create_unicode_buffer(64)
            user.GetWindowThreadProcessId(handle, ctypes.byref(owner))
            user.GetClassNameW(handle, name, 64)
            if owner.value == process.pid and name.value == "gc471_arcade":
                found.append(handle)
            return True
        user.EnumWindows(each, 0)
        return found[0]
    for wide in (0, 1):
        folder = HERE / f"minimized-{wide}"
        folder.mkdir()
        shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
        env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
        process = subprocess.Popen([str(HERE / "exe/gc471_pc.exe"), "--fast", "--auto", "--quick", "--free", "0", "--idle", "900000", "--profile", str(folder),
                                    "--set", "picture.smooth=1", "--set", f"picture.wide={wide}"], env=env, cwd=folder)
        try:
            log = folder / "arcade.log"
            for _ in range(240):
                if log.exists() and "Start CSelectMusicTask" in log.read_text(errors="replace"):
                    break
                time.sleep(.5)
            time.sleep(6)
            handle, before = window(process), memory(process)
            user.ShowWindow(handle, 6)
            time.sleep(15)
            hidden, after = bool(user.IsIconic(handle)), memory(process)
            user.ShowWindow(handle, 9)
            time.sleep(2)
            expect(hidden and process.poll() is None and after < before + 40,
                   f"minimized {'with' if wide else 'without'} the wide picture: {before:.0f} MB before, {after:.0f} MB after 15 seconds, and it goes on")
        finally:
            process.kill()


def windows(expect):
    """Part 6."""
    sizes = {(1920, 1080): True, (2560, 1080): True, (3440, 1440): True, (5120, 1440): True, (1024, 768): True, (800, 1280): True,
             (760, 1280): False, (720, 1280): False, (1080, 1920): False, (600, 1280): False}

    def go(size):
        """One run with a picture or two, with the wide picture and without it."""
        return [run(f"{size[0]}x{size[1]}-{on}", "411:2", f"picture.wide={on}", "picture.scale=2", size=size, last=1310, every=1299)[0] for on in (0, 1)]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(sizes, pool.map(go, sizes)))
    for size, wide in sizes.items():
        usual, now = ran[size]
        shown = now / "001299-wide.bmp"
        same = False
        if wide and shown.exists():
            picture = pixels(shown)
            same = picture.shape == (size[1], size[0], 3) and np.array_equal(center(picture), pixels(usual / "001299-usual.bmp")) and beside(picture).max() > 20
        elif not wide:
            same = not shown.exists() and np.array_equal(pixels(now / "001299-usual.bmp"), pixels(usual / "001299-usual.bmp"))
        expect(same, f"{size[0]} x {size[1]}: {'the game is as large as before, with the scenery beside it' if wide else 'no room, so nothing changes'}")


def main():
    """Runs all parts. Returns 1 when one fails."""
    clock, faults = time.time(), []
    (HERE / "exe").mkdir(parents=True)
    shutil.copy2(BUILD / "Release/gc471_pc.exe", HERE / "exe")
    shutil.copy2(BUILD / "soft9/Release/d3d9.dll", HERE / "exe")

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        if not true:
            faults.append(what)

    if "--windows" not in sys.argv:
        songs(expect)
    if "--songs" not in sys.argv:
        held(expect)
        minimized(expect)
        windows(expect)
    print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
    if not faults:
        for f in HERE.rglob("*.bmp"):
            f.unlink()
    return int(bool(faults))


if __name__ == "__main__":
    os.chdir(ROOT)
    sys.exit(main())
