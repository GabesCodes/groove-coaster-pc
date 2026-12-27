"""The PC edition's wide picture: what is beside a song, that the game's own picture stays as it is, and the wide menus.

    cmake --build --preset Win32 --target gc471_pc soft9
    python decomp/tests/test_widescreen.py             # fifteen minutes
    python decomp/tests/test_widescreen.py --songs     # only parts 1 to 3
    python decomp/tests/test_widescreen.py --windows   # only parts 4 to 6
    python decomp/tests/test_widescreen.py --menus     # only part 7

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
7. The menus from the title to the end of a game, with favorites, tabs, items, skins and sounds: everything that the game
   shows is somewhere in the window, apart from what KEPT_OUT names. Jacket, titles and tabs are the game's own at their
   new places. In a window that is not wide enough they look as in the game.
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
from PIL import Image, ImageFilter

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


def crack(path):
    """How much of the circle at 800 units, where the rays of pattern 6 go on, has a dark hairline. 0 to 1."""
    with Image.open(path) as picture:
        grey = picture.convert("L")
    closed = grey.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3))
    gap = np.asarray(closed).astype(int) - np.asarray(grey).astype(int)
    h, w = gap.shape
    y, x = np.mgrid[:h, :w]
    x, y = (x + .5 - w / 2) * 1280 / h, (y + .5 - h / 2) * 1280 / h
    ring = (abs(np.hypot(x, y) - 797.5) < 7.5) & (abs(x) > 364)
    turn = np.degrees(np.arctan2(y, x)).astype(int)
    return len(np.unique(turn[ring & (gap > 5)])) / len(np.unique(turn[ring]))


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
        if chart == "65:0":                                        # its rays go on in a ring of their own
            cracks = [crack(wide / f"{f:06d}-wide.bmp") for f in sorted(frames[f"wide-{name}"])]
            expect(len(cracks) > 4 and max(cracks) < .05, f"{chart}: no crack where the rays go on, {max(cracks):.3f} of the circle at most")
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


# What the wide menus leave out on purpose: bands, boxes and glows that only fit the game's narrow screen and have others in
# their place, and the black bar with the version of the arcade's program.
KEPT_OUT = {"common_eng imc_ctrl_anim/imc_ctrl", "common_eng imc_foot/imc_foot_back/ifoot_back_shape", "demo2_eng imc_title",
            "result_eng imc_music_info", "selectmode2_eng ", "selectmusic2_eng imc_focus/imc_focus_base", "selectmusic2_eng imc_focus/imc_focus_base/imc_ca"}


def menus(expect):
    """Part 7."""
    def press(task, *frames):
        """Options that push the left stick to the right so many frames after a screen has opened."""
        return [x for f in frames for x in ("--repeat", f"{task}+{f}-{f + 2}:5000:8")]
    letters = "BDDTRRLUUDDDDDDTUUUB"
    jobs = {"list": ((1720, 720), 4400, 20, ["--auto", "--list", letters]),
            "items": ((1720, 720), 3700, 20, ["--auto", "--list", "BDDB", *press("CDifficultyTask", 54)]),
            "skins": ((1280, 720), 3700, 20, ["--auto", "--list", "BDDB", *press("CDifficultyTask", 54, 68), *press("CCustomTask", 60)]),
            "sounds": ((2560, 720), 3700, 20, ["--auto", "--list", "BDDB", *press("CDifficultyTask", 54, 68, 82), *press("CCustomTask", 60, 74)]),
            "game": ((1280, 960), 14500, 25, ["--auto", "--free", "1"]),
            # Every single picture after a quick start: what was drawn during it must not be in the first one.
            "quick": ((700, 292), 5600, 400, ["--quick", "--auto", "--list", "BDDB", "--set", "wide.always=1", "--set", "picture.smooth=1"]),
            "narrow": ((900, 1000), 3700, 50, ["--auto", "--list", letters])}
    # The same again with the faster display. Its Direct3D refuses the managed pool, for whoever asks for it.
    jobs["faster"] = (*jobs["list"][:3], [*jobs["list"][3], "--set", "picture.modern=1"])

    def go(name):
        """One run through the menus."""
        size, frames, every, options = jobs[name]
        folder = HERE / f"menus-{name}"
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
        shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
        (folder / "pc.ini").write_text(f"picture.wide=1\nlist.open=0\nwide.width={size[0]}\nwide.height={size[1]}\n")
        env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
        if name == "faster":
            env |= {"SOFT9_EX": "1", "SOFT9_LOG": str(folder / "soft9.log")}
        code = subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--profile", str(folder), "--frames", str(frames), "--shots", str(every), str(folder / "p"),
                               *options], env=env, cwd=folder, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS).returncode
        return folder / "p", (folder / "arcade.log").read_text(errors="replace"), code
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(jobs, pool.map(go, jobs)))

    def ready(name):
        """The frame in which the game had loaded. It depends on the disk, and all that follows moves with it."""
        return re.search(r"^ *(\d+) Start CGameTotalTask", ran[name][1], re.M)[1]
    for _ in range(8):
        if ready("list") == ready("faster"):
            break
        ran["faster"] = go("faster")
        if ready("list") != ready("faster"):
            ran["list"] = go("list")
    seen = set()
    for name, (_, log, code) in ran.items():
        if name == "faster":       # there is no graphics card behind the test's Direct3D that could show the pictures so
            log = re.sub(r"^.*newer way to show pictures does not work, so the usual one is used: device .*$", "", log, flags=re.M)
        count = re.search(r"Menus arranged for the window: (\d+) frames", log)
        stray = re.findall(r"no place for a picture: (.*)$", log, re.M)
        lost = {m for m in re.findall(r"not shown in \d+ frames: (.*)$", log, re.M)} - KEPT_OUT
        seen |= set(re.findall(r"Start (C\w+Task)", log))
        expect(code == 0 and log.rstrip().endswith("Ended") and "cannot be arranged" not in log and "does not work" not in log and count and int(count[1]) > 40 and not lost and not stray,
               f"menus, {name} at {jobs[name][0][0]} x {jobs[name][0][1]}: {count[1] if count else 0} pictures, nothing is missing {sorted(lost) or ''}, nothing without a place {stray or ''}")
    wanted = {"CTitleTask", "CStartTask", "CCustomTask", "CSelectGameTask", "CSelectMusicTask", "CDifficultyTask", "CResultTask", "CRewardTask", "CGameOverTask"}
    expect(wanted <= seen, f"menus: all screens were there {sorted(wanted - seen) or ''}")

    def alike(wide, there, usual, here):
        """How alike a part of the wide picture and one of the game's are, 1 at most."""
        with Image.open(wide) as a, Image.open(usual) as b:
            size = (120, max(8, round(120 * (there[3] - there[1]) / (there[2] - there[0]))))
            x, y = (np.asarray(i.convert("L").resize(size, Image.BILINEAR, box=part)).astype(float).ravel() for i, part in ((a, there), (b, here)))
        return float(np.corrcoef(x, y)[0, 1])
    folder, log, _ = ran["list"]
    lines = [int(n) for n in re.findall(r"^ *(\d+) List: tab \d+, row \d+", log, re.M)]
    found = {"jacket": [], "title": [], "tabs": []}
    for shot in sorted(folder.glob("*-wide.bmp")):
        if not any(20 < int(shot.name[:6]) - n < 34 for n in lines[4:]):  # the list stands still
            continue
        usual = shot.with_name(shot.name[:6] + ".bmp")
        # Places in the window of 1720 x 720, for which the arrangement was designed, and on the game's screen.
        found["jacket"].append(alike(shot, (923, 101, 1139, 317), usual, (41, 499, 233, 691)))
        found["title"].append(alike(shot, (107.5, 248.9, 420.8, 282.6), usual, (16, 352.5, 309, 384)))
        found["tabs"].append(alike(shot, (104, 86, 612, 116), usual, (188, 153.5, 716, 184.5)))
    expect(len(found["jacket"]) > 3 and all(np.median(v) > .9 for v in found.values()),
           f"menus: the same at another place in {len(found['jacket'])} pictures of the list: {', '.join(f'{k} {np.median(v or [0]):.3f}' for k, v in found.items())}")
    folder = ran["faster"][0]
    refused = [line for line in (folder.parent / "soft9.log").read_text().splitlines() if "managed pool" in line]
    # Up to where both runs did the same in the same frames. The list of the songs loads in the background, too. So do its
    # small pictures, and the log does not tell when: the usual display differs from itself in one picture now and then.
    told = [[(int(n), what) for n, what in re.findall(r"^ *(\d+) ((?:Start|List:|  play) .*)$", ran[k][1], re.M)] for k in ("list", "faster")]
    until = next((min(a[0], b[0]) for a, b in zip(*told) if a != b), jobs["list"][1])
    pairs = [(p, folder / p.name) for p in sorted(ran["list"][0].glob("*-wide.bmp")) if int(p.name[:6]) < until]
    odd = [p.name for p, q in pairs if not q.exists() or p.read_bytes() != q.read_bytes()]
    expect("newer way to show pictures does not work" in ran["faster"][1] and not refused and len(pairs) > 100 and len(odd) < 3,
           f"menus, faster display: {len(pairs) - len(odd)} of {len(pairs)} pictures as with the usual one {odd or ''}, no memory refused {refused or ''}")
    folder, log, _ = ran["narrow"]
    apart = []
    for shot in sorted(folder.glob("*-wide.bmp")):
        left, top, right, bottom = place(900, 1000)
        with Image.open(shot) as a, Image.open(shot.with_name(shot.name[:6] + ".bmp")) as b:
            small = np.asarray(b.convert("RGB").resize((right - left, bottom - top), Image.BILINEAR)).astype(int)[60:940]
            apart.append(np.abs(np.asarray(a.convert("RGB").crop((left, top, right, bottom))).astype(int)[60:940] - small).mean())
    expect(len(apart) > 40 and np.median(apart) < 4 and max(apart) < 14, f"menus, narrow: as in the game, {np.median(apart):.1f} of 255 apart, {max(apart):.1f} at most")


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

    parts = sys.argv[1:]
    if set(parts) - {"--songs", "--windows", "--menus"}:
        raise SystemExit(__doc__)
    if not parts or "--songs" in parts:
        songs(expect)
    if not parts or "--windows" in parts:
        held(expect)
        minimized(expect)
        windows(expect)
    if not parts or "--menus" in parts:
        menus(expect)
    print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
    if not faults:
        for f in HERE.rglob("*.bmp"):
            f.unlink()
    return int(bool(faults))


if __name__ == "__main__":
    os.chdir(ROOT)
    sys.exit(main())
