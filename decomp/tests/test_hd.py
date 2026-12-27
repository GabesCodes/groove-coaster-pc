"""HD pictures in the menus: that they are at the right place, belong to the right thing, and never do any harm.

    python decomp/tests/test_hd.py              # five minutes
    python decomp/tests/test_hd.py --pack <HD>  # with a real pack too
    python decomp/tests/test_hd.py --menus      # only parts 8 and 9, and the real pack if one is named
    python decomp/tests/test_hd.py --reload     # only part 9

Needs the test renderer in `build/Win32/soft9`, see AGENTS.md. Makes a pack of its own from the files of the game: every picture is
the game's own, twice or three times as large. So in a window of 720 x 1280 pixels the menus must look exactly as without a pack, and any
picture at a wrong place, of another song or with a wrong face is seen at once. Each run saves both pictures of the same frame. They are
not equal in every pixel: small jackets, which the game draws scaled down, are smoother, and a navigator who fades in has one face and
not one over the other. That makes at most 12 of 255 in a block of 40 x 40 pixels. When customizing, two
pictures are always a little different. The game squeezes the head of the chosen navigator from 108 pixels into 106 and leaves two out. And
the title lies between two pixels, where the game mixes in the black of invisible pixels, so its letters have a dark edge.

1. Song list, difficulty, result, customizing and all faces of the navigators look the same, and the better pictures were really drawn.
2. Controls: a pack that is off by some pixels, and one with the pictures of other songs, are noticed.
3. In a larger window the better pictures are really seen with more detail, also without the wide picture.
4. Broken packs: missing and damaged files, wrong sizes, wrong marks, paths that lead out of the folder, another version. The rest
   of the pack goes on, and the game's own pictures are shown.
5. The budget is kept while the list runs through many songs. Switching, reloading and losing all textures do no harm.
6. A song looks the same with and without a pack, and nothing is read while it is played.
7. Without a pack, and with HD pictures off, nothing of it is there. The files of the pack and of the game are the same afterwards.
8. Menu graphics: every picture of the five movies is the same as the game's own, in all screens and one after the other, also those
   that a game hardly ever shows. What the PC edition has painted anew stays. Small pictures are averaged and not picked from, nothing
   of a sheet shows beside its neighbor, and each category works without the others, also with a pack that knows only four.
9. The pack is read again while a menu is open, each time another one: all of it, half of it, and one without menu graphics. The menu
   goes on and looks the same, also in the frames in which only some of its pictures were compared with the new pack. And what the
   thread makes of a face and its figure is right to the last pixel, when a new pack has another figure in a file of the same
   name, and when two faces are at different places of the figure.
"""
import concurrent.futures
import hashlib
import os
import pathlib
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
from hd_pack import JACKET, ROOT, Game, movie_pictures, whole_mark  # noqa: E402

HERE = OUT / f"hd-{os.getpid()}"
BUILD = ROOT / "build/Win32"
FIELDS = ((0, 197, 374, 34), (198, 0, 314, 34), (0, 232, 374, 24), (198, 180, 314, 16))
PARTS = ((0, 0, 128, 128), (128, 32, 60, 60), (128, 0, 32, 32))
FACES = 34                                                             # navigators from here on in part 1: Seine, with a face of her own
EYES = [(0, 0), (180, 0), (360, 0), (540, 0), (720, 0), (0, 360)]
MOUTHS = [(0, 180), (180, 180), (360, 180), (540, 180), (720, 180)]
STATES = {(e, m) for row in ((5, 0, 1, 1, 0), (1, 1, 1, 1, 0), (1, 1, 1, 1, 4), (2, 0, 3, 2, 3), (3, 3, 2, 2, 3), (4, 4, 1, 1, 4))
          for e in row[:2] for m in row[2:]}
MOVIES = {"selectmusic2_eng": 115, "common_eng": 73, "result_eng": 59, "selectmode2_eng": 210, "custom2_eng": 83}
START = "start2_eng"                                                   # the PC edition has painted some of its pictures anew
PAINTED = {31, 36, 40, 43, 59, 60, 61, 62, 63, 64, 65, 73}                 # cleanStart() of cards.cpp
FACE_AT = {33: (493, 805)}                                             # facePlaces of selectgame.cpp, by id


def over(low, high):
    """A picture with alpha over another one, as the graphics card mixes the two one after the other over the same background."""
    a, b = low.astype(float) / 255, high.astype(float) / 255
    alpha = b[:, :, 3:] + a[:, :, 3:] * (1 - b[:, :, 3:])
    color = (b[:, :, :3] * b[:, :, 3:] + a[:, :, :3] * a[:, :, 3:] * (1 - b[:, :, 3:])) / np.maximum(alpha, 1e-6)
    return np.rint(np.concatenate((color, alpha), 2) * 255).astype(np.uint8)


def make_menus(folder, change=None, only=None):
    """The category `menus` from the game's own files, twice as large. `change(source, number, pixels)` gives other pixels."""
    game, lines, saves = Game(), [("gc-hd", 1, "menus")], []
    (folder / "menus/art").mkdir(parents=True)

    def add(source, number, sign, pixels, group=""):
        """A picture and its line."""
        name = source.split("/", 1)[1].replace("/", "-") + ("" if number is None else f"-{number}")
        h, w = pixels.shape[:2]
        lines.append((f"data/{source}" + ("" if number is None else f"#{number}"), sign, 0, 0, w, h, f"art/{name}.png", 2 * w, 2 * h, "smooth", group))
        saves.append((folder / "menus/art" / f"{name}.png", change(source, number, pixels) if change else pixels, 2))
    for movie in (*MOVIES, START):
        for n, pixels in enumerate(movie_pictures(game.path(f"2d_boost/{movie}.mtx").read_bytes())):
            preview = movie == "selectmode2_eng" and 56 <= n < 136
            add(f"2d_boost/{movie}.mtx", n, whole_mark(pixels), pixels, f"s{n // 4}" if preview else "")
    for kind, names in (("menu", "*_eng.dds"), ("item", "*.dds"), ("skin", "*.dds"), ("se", "*.dds"), ("navigator", "nv*.dds")):
        for path in sorted((game.installed / "2d_boost" / kind).glob(names)):
            found = game.picture(f"2d_boost/{kind}/{path.name}")
            if found and all(v & (v - 1) == 0 for v in found[1].shape[:2]):
                add(f"2d_boost/{kind}/{path.name}", None, *found)
    if only:
        kept = [k for k, line in enumerate(lines[1:]) if only(line[0])]
        lines, saves = [lines[0], *(lines[k + 1] for k in kept)], [saves[k] for k in kept]
    (folder / "menus/index.tsv").write_text("\n".join("\t".join(map(str, line)) for line in lines) + "\n", encoding="utf-8", newline="\n")
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        list(pool.map(save, saves))
    return len(saves)


def save(job):
    """Writes a picture, each pixel `by` times."""
    path, pixels, by = job
    Image.fromarray(np.ascontiguousarray(pixels).repeat(by, 0).repeat(by, 1)).save(path, compress_level=1)


def make_pack(folder, sheets, shift=0, swap=False):
    """A pack from the game's own files, with these menu sheets of songs. `shift` moves the pictures of the songs, `swap` gives each song those of the next one."""
    game, lines, saves = Game(), {k: [] for k in ("jackets", "typography", "navigators", "avatars")}, []

    def add(category, source, sign, rect, pixels, name, by, pose="", nearest=False):
        """A picture and its line."""
        path = f"art/{name}.png"
        saves.append((folder / category / path, pixels, by))
        lines[category].append((f"data/{source}", sign, *rect, path, pixels.shape[1] * by, pixels.shape[0] * by, "nearest" if nearest else "smooth", pose))
    found = [(n, *game.picture(f"stage/2d/{n}")) for n in sheets if game.picture(f"stage/2d/{n}")]
    for k, (name, crc, pixels) in enumerate(found):
        drawn = found[(k + 1) % len(found)][2] if swap else pixels
        for category, rects in (("jackets", (JACKET,)), ("typography", FIELDS)):
            for x, y, w, h in rects:
                part = drawn[y:y + h, x:x + w]
                if shift:
                    part = np.roll(part, shift, 1)
                if category == "jackets" or part[:, :, 3].any():
                    if category == "jackets":
                        part = part.copy()
                    add(category, f"stage/2d/{name}", crc, (x, y, w, h), part, f"{name[:-9]}-{x}-{y}", 2)
    for name in sorted(game.installed.glob("2d_boost/avatar/*.dds"))[:60]:
        crc, pixels = game.picture(f"2d_boost/avatar/{name.name}")
        for x, y, w, h in PARTS:
            add("avatars", f"2d_boost/avatar/{name.name}", crc, (x, y, w, h), pixels[y:y + h, x:x + w], f"{name.stem}-{w}", 3, nearest=True)
    for folder_ in sorted((game.installed / "2d_boost/navigator").glob("0[34]?_*")):
        source, id_ = f"2d_boost/navigator/{folder_.name}/base.dds", int(folder_.name[:3]) - 1
        crc, base = game.picture(source)
        face = game.picture(f"2d_boost/navigator/{folder_.name}/face.dds") if (folder_ / "face.dds").exists() else None
        if face and id_ not in FACE_AT:
            continue
        if face:
            x, y = FACE_AT[id_][0] - (720 - base.shape[1]), FACE_AT[id_][1] - (1280 - base.shape[0])
            w = min(180, base.shape[1] - x)

            def pose(e, m, x=x, y=y, w=w, base=base, face=face[1]):
                """The figure with a pair of eyes and a mouth on it."""
                part = base[y:y + 180, x:x + w]
                for u, v in (EYES[e], MOUTHS[m]):
                    part = over(part, face[v:v + 180, u:u + w])
                return part
            for e, m in sorted(STATES - {(5, 1)}):
                add("navigators", source, crc, (x, y, w, 180), pose(e, m), f"{folder_.name}-e{e}m{m}", 2, f"e{e}m{m}")
            base = base.copy()
            base[y:y + 180, x:x + w] = pose(5, 1, base=game.picture(source)[1])
        add("navigators", source, crc, (0, 0, base.shape[1], base.shape[0]), base, folder_.name, 2)
    for category in lines:
        (folder / category / "art").mkdir(parents=True)
        text = "\n".join("\t".join(map(str, line)) for line in [("gc-hd", 1, category), *lines[category]])
        (folder / category / "index.tsv").write_text(text + "\n", encoding="utf-8", newline="\n")
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        list(pool.map(save, saves))
    return {k: len(v) for k, v in lines.items()}


def run(name, frames, *options, every=0, settings=(), pack=None, size=(720, 1280), look=None):
    """One run. `look(frame, better, game)` gets both pictures of a frame, which are deleted then. Returns the log and the exit code."""
    if shutil.disk_usage(OUT).free < 5 << 30:
        raise SystemExit("There is too little room on the disk")
    folder = HERE / name
    (folder / "p").mkdir(parents=True, exist_ok=True)
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    values = {"wide.width": size[0], "wide.height": size[1], "list.open": 0, "hd.mode": 1, "hd.tell": 1, "hd.folder": (pack or HERE / "none").as_posix()}
    values.update(s.split("=", 1) for s in settings)
    (folder / "pc.ini").write_text("\n".join(f"{k}={v}" for k, v in values.items()) + "\n", encoding="utf-8")
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    shots = ["--shots", str(every), str(folder / "p")] if every else []
    process = subprocess.Popen([str(HERE / "exe/gc471_pc.exe"), "--fast", "--profile", str(folder), "--frames", str(frames), *shots, *options], env=env,
                               cwd=folder, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)

    def pictures(last):
        """Looks at the frames that are complete."""
        there = sorted(int(p.name[:6]) for p in (folder / "p").glob("??????.bmp"))
        for n in there if last else there[:-1]:
            better, usual = folder / f"p/{n:06d}-wide.bmp", folder / f"p/{n:06d}.bmp"
            if look and better.exists():
                look(n, better, usual)
            for p in (folder / "p").glob(f"{n:06d}*.bmp"):
                p.unlink()
    while process.poll() is None:
        pictures(False)
        time.sleep(.05)
        if any(folder.glob("crash-*")):                                # it says so in a window, and nobody is there to close it
            time.sleep(2)
            process.kill()
            process.wait()
            return (folder / "arcade.log").read_text(errors="replace"), "crash"
    pictures(True)
    return (folder / "arcade.log").read_text(errors="replace"), process.returncode


def total(log, what):
    """A number of the line that hdTotals() writes."""
    line = re.search(r"HD pictures: drawn .*", log)
    pattern = {"drawn": r"drawn (\d+)", "failed": r"(\d+) failed", "textures": r"(\d+) textures", "freed": r"(\d+) freed", "in song": r"(\d+) read in a song",
               "vain": r"(\d+) in vain", "early": r"(\d+) ready before", "most": r"of [\d.]+, ([\d.]+) at most"}[what]
    return float(re.search(pattern, line[0])[1]) if line else 0


class Compare:
    """Collects how far the menus are from the game's own picture, as the largest difference of a block of 40 x 40 pixels."""

    def __init__(self, known=()):
        """Nothing is compared yet. `known` are places that always differ a little, see above: left, top, right, bottom in blocks."""
        self.worst, self.known, self.rest = [], known, []

    def __call__(self, frame, better, usual):
        """Compares two files. For run()."""
        with Image.open(better) as a, Image.open(usual) as b:
            a, b = (np.asarray(i.convert("RGB")).astype(int) for i in (a, b))
        difference = np.abs(a - b).mean(2).reshape(32, 40, 18, 40).mean((1, 3))
        others = difference.copy()
        for left, top, right, bottom in self.known:
            others[top:bottom, left:right] = 0
        self.rest.append(float(others.max()))
        self.worst.append((float(difference.max()), frame, [int(v) * 40 for v in np.unravel_index(difference.argmax(), difference.shape)]))

    def same(self):
        """Whether the pictures are the same, see above."""
        return max(self.worst)[0] < 12 and np.median(self.rest) < 1

    def text(self):
        """The result in words."""
        value, frame, (y, x) = max(self.worst)
        return f"{len(self.worst)} pictures, {value:.2f} of 255 apart at most, frame {frame} at {x}, {y}"


PLAIN = "picture.wide=0"
LETTERS = "BDDTRRLUUDDDDDDDDDDDDB"
CUSTOM = ("--repeat", "-CCustomTask:60:16", "--repeat", "CCustomTask+40-60000:14:2")


AT = {"selectmusic2_eng": (2700, 2780, ("--auto", "--list", "U" + "T" * 9)), "common_eng": (2700, 2780, ("--auto", "--list", "U" + "T" * 9)),
      "custom2_eng": (1400, 1500, CUSTOM), "selectmode2_eng": (3180, 3340, ("--auto", "--list", "BDDB", "--repeat", "CDifficultyTask+54-56:5000:8")),
      "result_eng": (11000, 13000, ("--auto", "--free", "1"))}


def parade(name, movie, pack, *settings, size=(720, 1280)):
    """Every picture of a movie from a pack, as {number: pixels in the window}, and the log and the exit code."""
    first, last, options = AT[movie]
    shots, times, scale = {}, 4, size[0] / 720

    def look(n, a, b):
        """Keeps the pictures of the window until the log says what they show."""
        with Image.open(a) as i:
            shots[n] = np.asarray(i.convert("RGB")).copy()
    log, code = run(name, last, *options, every=10 if movie == "result_eng" else 2, pack=pack, size=size, look=look,
                    settings=(PLAIN, f"test.from={first}", f"hd.parade={times}", f"hd.movie={movie}", "hd.now=1", "menu.limits=0", *settings))
    out, frames = {}, sorted(shots)
    for at, number, *place in re.findall(r"^ *(\d+) Parade: page \d+, picture (\d+) of \w+ at (\d+) (\d+) (\d+) (\d+)", log, re.M):
        begun = [n for n in frames if n >= int(at)]                    # its last frame counts: comparing them takes a few
        if len(begun) >= times:
            x, y, w, h = (round(int(v) * scale) for v in place)
            out[int(number)] = shots[begun[times - 1]][y:y + h, x:x + w]
    return out, log, code


def menus(expect, well, pack):
    """Part 8."""
    none = HERE / "four"                                               # as made before there were menu graphics
    for category in ("jackets", "typography", "navigators", "avatars"):
        shutil.copytree(pack / category, none / category)

    # Every picture of the movies, and controls: moved by some pixels, and one picture in the place of another
    def moved(source, number, pixels):
        """The picture four pixels beside its place."""
        return np.roll(pixels, 4, 1)
    make_menus(HERE / "menus-off", moved, lambda s: "selectmusic2" in s)

    def dots(source, number, pixels):
        """Stands for the small jackets: black and white in turns. Averaged that is grey, picked from it is not."""
        h, w = pixels.shape[:2]
        return np.dstack([np.indices((h, w)).sum(0) % 2 * 255] * 3 + [np.full((h, w), 255)]).astype(np.uint8)
    make_menus(HERE / "menus-dots", dots, lambda s: any(s.endswith(f"selectmusic2_eng.mtx#{n}") for n in range(30, 60)))
    for path in (HERE / "menus-dots/menus/art").glob("*.png"):         # four times the size, a pattern of single pixels
        Image.fromarray(dots("", 0, np.zeros((392, 392, 4)))).save(path, compress_level=1)
    path = HERE / "menus-dots/menus/index.tsv"
    path.write_text(path.read_text(encoding="utf-8").replace("\t196\t196\t", "\t392\t392\t"), encoding="utf-8", newline="\n")
    jobs = {(m, k): (f"all-{m}-{k}", m, *how) for m in MOVIES for k, how in (("own", (pack,)), ("game", (none,)))}
    jobs["selectmusic2_eng", "off"] = ("all-off", "selectmusic2_eng", HERE / "menus-off")
    jobs["selectmusic2_eng", "dots"] = ("all-dots", "selectmusic2_eng", HERE / "menus-dots")
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(jobs, pool.map(lambda k: parade(*jobs[k]), jobs)))
    for movie, count in MOVIES.items():
        (own, log, code), (game, other, code_) = ran[movie, "own"], ran[movie, "game"]
        told = {int(n) for n in re.findall(rf"HD menu drawn in \w+: data/2d_boost/{movie}.mtx#(\d+) ", log)}
        apart = max((float(np.abs(own[n].astype(int) - game[n]).mean()), n) for n in own if n in game)
        expect(well(log, code) and well(other, code_) and set(range(count)) <= told and set(range(count)) <= set(own) & set(game) and apart[0] < 1.5
               and "HD menu drawn" not in other, f"{movie}: all {count} pictures are drawn from the pack and look the same, {apart[0]:.2f} of 255 apart at most, number {apart[1]}")
    game, off, small = (ran["selectmusic2_eng", k][0] for k in ("game", "off", "dots"))
    noticed = sum(np.abs(off[n].astype(int) - game[n]).mean() > 1.5 for n in range(115))
    expect(noticed > 90, f"control: four pixels beside its place is noticed for {noticed} of 115 pictures")
    grey = [small[n].astype(int) for n in range(30, 60)]
    expect(all(g.std() < 3 and 115 < g.mean() < 140 for g in grey), f"the 30 small jackets are averaged: a pattern of single pixels is grey, {max(g.std() for g in grey):.1f} apart")

    # What the PC edition has painted anew
    log, code = run("painted", 2400, "--auto", every=20, settings=(PLAIN, "hd.now=1", "test.from=1500"), pack=pack)
    kept = {int(n) for n in re.findall(rf"picture (\d+) of {START} is another one here", log)}
    used = {int(n) for n in re.findall(rf"{START}.mtx#(\d+) ", log)}
    expect(well(log, code) and kept and kept <= PAINTED and not used & PAINTED and len(used) > 3,
           f"start screen: {len(used)} pictures are drawn, {len(kept)} that the PC edition has painted stay")

    # Neighbors in a sheet: what is beside the part that is drawn may have any color, also in a small window
    strips = ("--repeat", "-CCustomTask:60:16", *(x for n in (30, 60, 90) for x in ("--repeat", f"CCustomTask+{n}-{n + 2}:5000:8")), "--repeat", "CCustomTask+130-60000:14:2")

    def colored(color, upper=False):
        """All sheets with one of their two strips in a color. The list draws the upper one, rows 0 to 41, and the tab the lower
        one of the navigator that the player has, Seine. So that one keeps it."""
        def change(source, number, pixels):
            """The sheet with that strip colored."""
            pixels = pixels.copy()
            if upper:
                pixels[:41] = color
            elif "nv034" not in source:
                pixels[42:] = color
            return pixels
        return change
    sheets = {"green": colored((0, 255, 0, 255)), "blue": colored((0, 0, 255, 255)), "upper": colored((0, 0, 255, 255), True)}
    for name, change in sheets.items():
        make_menus(HERE / f"strips-{name}", change, lambda s: "navigator/" in s)
    seen = {k: {} for k in sheets}

    def strip(name):
        """Customizing in a small window, with one of these packs."""
        def look(n, a, b):
            """Notes what the window shows."""
            seen[name][n] = hashlib.sha1(a.read_bytes()).hexdigest()
        return run(f"strips-{name}", 1900, *strips, every=20, settings=(PLAIN, "hd.now=1", "menu.limits=0", "test.from=1300"), pack=HERE / f"strips-{name}", size=(500, 889), look=look)
    for _ in range(8):             # until all came to the screen in the same frame: loading takes one more now and then
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            ran = dict(zip(sheets, pool.map(strip, sheets)))
        if len({re.search(r"^ *(\d+) Start CCustomTask", log, re.M)[1] for log, _ in ran.values()}) == 1:
            break
        for k in sheets:
            seen[k].clear()
            shutil.rmtree(HERE / f"strips-{k}/p")
            (HERE / f"strips-{k}/arcade.log").unlink()
    told = {k: set(re.findall(r"HD menu drawn in \w+: (data/2d_boost/navigator/\w+.dds [\d ]+),", ran[k][0])) for k in sheets}
    same, other = (sum(seen["green"][n] == seen[k].get(n) for n in seen["green"]) for k in ("blue", "upper"))
    expect(all(well(*ran[k]) for k in sheets) and len(told["green"]) > 20 and same == len(seen["green"]) > 20 and other < same / 2,
           f"sheets: {len(told['green'])} strips, nothing of the other strip is seen in {same} of {len(seen['green'])} pictures; control: another strip is noticed in {len(seen['green']) - other}")

    # The categories by themselves, and a pack of four
    kinds = ("jackets", "typography", "navigators", "avatars", "menus")
    runs = {k: (pack, "hd.mode=2", f"hd.{k}=1") for k in kinds} | {"four": (none, "hd.mode=1"), "enhanced": (pack, "hd.mode=1"), "old": (pack, "hd.mode=2", "hd.jackets=1", "hd.typography=1")}

    def alone(name):
        """The menus with some categories. Returns which were drawn, the log and the exit code."""
        with_, *settings = runs[name]
        log, code = run(f"only-{name}", 3300, "--auto", "--list", "BDDB", every=60, settings=(PLAIN, "hd.now=1", "test.from=2700", *settings), pack=with_)
        return set(re.findall(r"HD drawn in \w+: (\w+)", log)) | ({"menus"} if "HD menu drawn" in log else set()), log, code
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(runs, pool.map(alone, runs)))
    wanted = {k: {k} - {"avatars"} for k in kinds} | {"four": {"jackets", "typography", "navigators"}, "enhanced": {"jackets", "typography", "navigators", "menus"}, "old": {"jackets", "typography"}}
    wrong = {k: sorted(ran[k][0]) for k in runs if ran[k][0] != wanted[k] or not well(*ran[k][1:])}
    expect(not wrong, f"each category by itself, all, those of a pack without menu graphics, and settings from before them {wrong or ''}")

    # The window that sells items. No card of the PC edition lacks any, so no other test sees it.
    log, code = run("buy", 3700, "--auto", "--list", "BDDB", "--repeat", "CDifficultyTask+54-56:5000:8", "--repeat", "CDifficultyTask+66-200:12:2", every=10,
                    settings=(PLAIN, "hd.now=1", "test.goods=0", "test.from=3000"), pack=pack, look=(look := Compare()))
    sold = {int(n) for n in re.findall(r"HD menu drawn in CDifficultyTask: data/2d_boost/selectmode2_eng.mtx#(\d+) ", log)}
    expect(well(log, code) and {0, 1, 27, 28} <= sold and sold & set(range(7, 27)) and max(look.worst)[0] < 12,
           f"the window that sells items: the same as the game's own, {look.text()}, with pictures {sorted(sold & set(range(37)))}")

    # Lines that make no sense
    def index(name, change):
        """A pack with one changed line, and whether the category is refused."""
        folder = HERE / f"line-{name}"
        make_menus(folder, None, lambda s: "common_eng" in s)
        path = folder / "menus/index.tsv"
        lines = [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines()]
        lines[4] = change(lines[4])
        path.write_text("\n".join("\t".join(line) for line in lines) + "\n", encoding="utf-8")
        log, code = run(f"line-{name}", 1700, "--auto", every=20, settings=(PLAIN, "hd.now=1", "test.from=1500"), pack=folder)
        return well(log, code), "HD menus cannot be used" in log, "HD menu drawn" in log
    faulty = {"part": lambda v: [*v[:4], str(int(v[4]) - 1), *v[5:]], "figure": lambda v: ["data/2d_boost/navigator/034_seine/base.dds", *v[1:]],
              "avatar": lambda v: ["data/2d_boost/avatar/invader.dds", *v[1:]], "deep": lambda v: [v[0].replace("common", "x/common"), *v[1:]],
              "number": lambda v: [v[0].split("#")[0] + "#-1", *v[1:]]}
    fine = {"beyond": lambda v: [v[0].split("#")[0] + "#4000", *v[1:]], "mark": lambda v: [v[0], v[1][:-1] + "0123456789abcdef"[int(v[1][-1], 16) ^ 1], *v[2:]]}
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip([*faulty, *fine], pool.map(lambda k: index(k, (faulty | fine)[k]), [*faulty, *fine])))
    wrong = {k: v for k, v in ran.items() if v != ((True, True, False) if k in faulty else (True, False, True))}
    expect(not wrong, f"{len(faulty)} lines that make no sense switch the category off, a picture that is not there or another one only itself {wrong or ''}")


def reload(expect, well, pack):
    """Part 9."""
    half = HERE / "half"                                               # every other graphic of the menus
    make_menus(half, None, lambda s: zlib.crc32(s.encode()) % 2)
    four = HERE / "no-menus"
    shutil.copytree(pack / "typography", four / "typography")
    swap = "hd.swap=" + "|".join(p.as_posix() for p in (half, pack, four, half, four, pack))
    jobs = {"list": (3000, ("--auto", "--list", "U" + "T" * 9), ("hd.reload=7", "test.from=2650")),
            "crowd": (3000, ("--auto", "--list", "U" + "T" * 9), ("hd.reload=7", "test.from=2650", "hd.parade=100000", "hd.movie=selectmusic2_eng")),
            "difficulty": (3400, ("--auto", "--list", "BDDB", "--repeat", "CDifficultyTask+54-56:5000:8"), ("hd.reload=5", "test.from=3000"))}
    looks = {k: Compare() for k in jobs}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(jobs, pool.map(lambda k: run(f"reload-{k}", jobs[k][0], *jobs[k][1], every=3, pack=pack, look=looks[k],
                                                     settings=(PLAIN, "wide.always=2600", swap, *jobs[k][2])), jobs)))
    for name, (log, code) in ran.items():
        times = len(re.findall(r"HD pictures: \d+ jackets", log))
        same = name == "crowd" or (looks[name].worst and max(looks[name].worst)[0] < 12)    # the crowd covers the menu
        expect(well(log, code) and times > 20 and total(log, "drawn") > 100 and same,
               f"the pack is read again {times} times in an open menu, {name}: {looks[name].text() if looks[name].worst else 'it does not go on'}, exit {code}")

    # Faces: figures of noise, so that a wrong place or an old figure cannot look right by chance
    def figures(folder, seed, apart=0):
        """A pack with one navigator. The faces are the same for each seed. With `apart` every second one is at another place."""
        (folder / "navigators/art").mkdir(parents=True)
        lines, made = [("gc-hd", "1", "navigators")], {}
        for line in (pack / "navigators/index.tsv").read_text(encoding="utf-8").splitlines()[1:]:
            field = line.split("\t")
            if "/034_seine/" not in field[0]:
                continue
            x, y, w, h = map(int, field[2:6])
            if field[10] and apart and len(made) % 2:
                y += apart
            noise = np.random.default_rng(seed if not field[10] else zlib.crc32(field[10].encode()))
            pixels = np.dstack([noise.integers(0, 256, (h * 2, w * 2, 3), np.uint8), np.full((h * 2, w * 2), 255, np.uint8)])
            Image.fromarray(pixels).save(folder / "navigators" / field[6], compress_level=1)
            lines.append((*field[:2], str(x), str(y), str(w), str(h), *field[6:]))
            made[field[6] if field[10] else "body"] = (x * 2, y * 2, pixels)
        (folder / "navigators/index.tsv").write_text("\n".join("\t".join(v) for v in lines) + "\n", encoding="utf-8", newline="\n")
        return made

    def expected(made, file, less, x, y, w, h):
        """The checksum of what the thread should have made."""
        left, top, face = made[file]
        out = made["body"][2][y:y + h, x:x + w].copy()
        out[top - y:top - y + face.shape[0], left - x:left - x + face.shape[1]] = face
        for _ in range(less):
            a, b = out.shape[0] // 2, out.shape[1] // 2
            out = ((out[:2 * a, :2 * b].astype(int).reshape(a, 2, b, 2, 4).sum((1, 3)) + 2) // 4).astype(np.uint8)
        return f"{zlib.crc32(out[:, :, [2, 1, 0, 3]].tobytes()):08x}"
    first, second, places = (figures(HERE / f"figure-{k}", *how) for k, how in (("first", (1,)), ("second", (2,)), ("places", (3, 40))))
    runs = {"swapped": ([first, second, first], ("hd.reload=120", f"hd.swap={(HERE / 'figure-second').as_posix()}|{(HERE / 'figure-first').as_posix()}"), "first"),
            "places": ([places], (), "places")}
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        ran = dict(zip(runs, pool.map(lambda k: run(f"faces-{k}", 3250, "--auto", "--list", "U" + "T" * 9, pack=HERE / f"figure-{runs[k][2]}", every=100000,
                                                    settings=(PLAIN, "wide.always=2620", *runs[k][1])), runs)))
    for name, (log, code) in ran.items():
        told = re.findall(r"HD face navigators/(\S+) after (\d+) reloads: (\d+) levels less, part (\d+) (\d+) (\d+) (\d+), (\w+)", log)
        made = runs[name][0]
        right = [(t[0], int(t[1])) for t in told if expected(made[0 if len(made) == 1 or t[1] == "0" else 2 - int(t[1]) % 2], t[0], *map(int, t[2:7])) == t[7]]
        rounds = {int(t[1]) for t in told}
        expect(well(log, code) and len(right) == len(told) > (40 if name == "swapped" else 13) and len(rounds) >= (4 if name == "swapped" else 1),
               f"faces, {name}: {len(right)} of {len(told)} pieces are right to the last pixel, in {len(rounds)} rounds, exit {code}")


def real_pack(expect, well):
    """Looks at the pack that `--pack` names."""
    real = pathlib.Path(sys.argv[sys.argv.index("--pack") + 1]).resolve()
    kinds = ("jackets", "typography", "navigators", "avatars", "menus")
    faces = ("--quick", "--auto", "--list", "U" * 100)
    older = ("hd.mode=2", *(f"hd.{k}=1" for k in kinds[:4]))
    sets = {"list": (3700, 5, ("--auto", "--list", LETTERS), ()), "custom": (4000, 10, CUSTOM, ("menu.limits=0",)),
            "faces": (6000, 4, faces, ("hd.faces=108", f"hd.navigator={FACES - 1}"))}
    # The graphics of the menus have new letters, which no limit for a difference can judge. They have their own part below.
    runs = {(name, how): (*what[:3], (*what[3], *(older if how == "older" else ()))) for name, what in sets.items() for how in ("older", "all")}
    looks = {k: Compare() for k in runs}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(runs, pool.map(lambda k: run("real-" + "-".join(k), runs[k][0], *runs[k][2], every=runs[k][1], settings=(PLAIN, *runs[k][3]), pack=real,
                                                    look=looks[k]), runs)))
    for (name, how), (log, code) in ran.items():
        there = re.search(r"HD pictures: (\d+) jackets, (\d+) letterings, (\d+) of navigators, (\d+) of avatars, (\d+) of menus", log)
        lines = [len((real / k / "index.tsv").read_text(encoding="utf-8").splitlines()) - 1 if (real / k).exists() else 0 for k in kinds]
        expect(there and [int(n) for n in there.groups()] == lines and "cannot be used" not in log, f"real pack, {name}, {how}: all of the pack is used, {lines}")
        look = looks[name, how]
        expect(well(log, code) and not total(log, "failed") and (how == "all" or (max(look.worst)[0] < 30 and np.median([w[0] for w in look.worst]) < 12)),
               f"real pack, {name}, {how}: like the game's own, only better, {look.text()}; {total(log, 'textures'):.0f} textures")
    if not (real / "menus/index.tsv").exists():
        return
    # Every graphic of the movies is on the screen what the file of the pack is: made as small as it is seen, over the color behind it
    files = {}
    for line in (real / "menus/index.tsv").read_text(encoding="utf-8").splitlines()[1:]:
        field = line.split("\t")
        if ".mtx#" in field[0]:
            movie, number = field[0].split("/")[-1].split(".mtx#")
            files[movie, int(number)] = real / "menus" / field[6]
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(MOVIES, pool.map(lambda m: parade(f"real-{m}", m, real), MOVIES)))
    for movie, count in MOVIES.items():
        shown, log, code = ran[movie]
        apart = []
        for (name, n), file in files.items():
            if name != movie or n not in shown:
                continue
            with Image.open(file) as picture:
                large = np.asarray(picture.convert("RGBA")).astype(float)
            h, w = shown[n].shape[:2]
            by = large.shape[0] // h
            large = large[:, :w * by]                                  # one is wider than the game's screen
            large[:, :, :3] *= large[:, :, 3:] / 255
            small = large.reshape(h, by, w, by, 4).mean((1, 3))
            apart.append((float(np.abs(small[:, :, :3] + np.array([0x60, 0x70, 0x80]) * (1 - small[:, :, 3:] / 255) - shown[n]).mean()), n))
        expect(well(log, code) and len(apart) == count and max(apart)[0] < 1.5,
               f"real pack, {movie}: {len(apart)} of {count} pictures are on the screen as in their files, {max(apart)[0]:.2f} of 255 apart at most, number {max(apart)[1]}")


def fingerprint(folder):
    """The content of a folder."""
    return {p.relative_to(folder).as_posix(): (hashlib.sha1(p.read_bytes()).hexdigest(), p.stat().st_mtime_ns) for p in sorted(folder.rglob("*")) if p.is_file()}


def main():
    """Runs the test. Exit code 1 with a fault."""
    clock, faults = time.time(), 0

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    def well(log, code):
        """Whether a run ended as it should."""
        return code == 0 and log.rstrip().endswith("Ended") and "does not work" not in log and "cannot be arranged" not in log
    for file in (BUILD / "Release/gc471_pc.exe", BUILD / "soft9/Release/d3d9.dll"):
        (HERE / "exe").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(file, HERE / "exe" / file.name)
    # Without a pack: which songs the test player passes, and that there is nothing of it.
    there = []
    bare, code = run("bare", 2600, "--auto", every=100, settings=(PLAIN,), look=lambda n, a, b: there.append(n))
    expect(well(bare, code) and not there and "HD" not in bare, "without a pack the menus are drawn as always")
    # A pack with a single jacket: the game says which sheets it draws.
    make_pack(HERE / "first", ["merrily_menu.dds"])
    first, code = run("first-run", 3700, "--auto", "--list", LETTERS, every=2, settings=(PLAIN,), pack=HERE / "first", look=lambda n, a, b: None)
    drawn, game = set(re.findall(r"HD: a picture of the game (512x256-\w+)", first)), Game()
    sheets = sorted(p.name for p in (game.installed / "stage/2d").glob("*_menu.dds") if (game.picture(f"stage/2d/{p.name}") or ("",))[0] in drawn)
    expect(well(first, code) and len(sheets) > 20, f"the test player passes {len(sheets)} songs")
    sheets = sorted({*sheets, "tentai_menu.dds", "tentai2_menu.dds"})     # two names for the same picture
    pack = HERE / "HD"
    counts = make_pack(pack, sheets)
    counts["menus"] = make_menus(pack)
    before = fingerprint(pack)
    print(f"     a pack of {counts}, {sum(p.stat().st_size for p in pack.rglob('*.png')) >> 20} MB", flush=True)
    if "--reload" in sys.argv:
        reload(expect, well, pack)
        print(f"{faults} faults; {time.time() - clock:.0f}s")
        return int(bool(faults))
    if "--menus" in sys.argv:
        menus(expect, well, pack)
        reload(expect, well, pack)
        if "--pack" in sys.argv:
            real_pack(expect, well)
        print(f"{faults} faults; {time.time() - clock:.0f}s")
        return int(bool(faults))
    for name, options in (("off", {"shift": 12}), ("other", {"swap": True})):
        make_pack(HERE / name, sheets, **options)

    # ---- 1 and 2
    seen = {k: Compare(((12, 6, 16, 8), (13, 2, 18, 4)) if k == "custom" else ()) for k in ("list", "faces", "custom", "game", "off", "other")}
    faces = ("--quick", "--auto", "--list", "U" * 100)
    jobs = {"list": (3700, 3, ("--auto", "--list", LETTERS), (), pack), "faces": (4900, 2, faces, ("hd.faces=144", f"hd.navigator={FACES - 1}"), pack),
            "custom": (2500, 5, CUSTOM, ("menu.limits=0",), pack), "game": (15000, 20, ("--auto", "--free", "1", "--list", "BDDDDB"), (), pack),
            "off": (3200, 10, ("--auto", "--list", LETTERS), (), HERE / "off"), "other": (3200, 10, ("--auto", "--list", LETTERS), (), HERE / "other")}
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(jobs, pool.map(lambda k: run(k, jobs[k][0], *jobs[k][2], every=jobs[k][1], settings=(PLAIN, *jobs[k][3]), pack=jobs[k][4], look=seen[k]), jobs)))
    for name in ("list", "faces", "custom", "game"):
        log, code = ran[name]
        expect(well(log, code) and seen[name].same() and len(seen[name].worst) > 100 and total(log, "drawn") > 100 and not total(log, "failed"),
               f"{name}: the same as the game's own, {seen[name].text()}; {total(log, 'drawn'):.0f} better ones were drawn")
    drawn = {m for name in ("list", "custom", "game") for m in re.findall(r"HD drawn in (C\w+): (\w+ \d+ \d+)", ran[name][0])}
    early = total(ran["list"][0], "early")
    expect(early > 20, f"list: {early:.0f} pictures of songs near the chosen one were ready before they were seen")
    # Not every song has an artist or a source. The game never draws the title for lines from the sheet, nor the avatars with 60 pixels here.
    drawn |= {(task, "names") for task, part in drawn if part in ("typography 0 232", "typography 198 180")}
    needed = {(task, part) for task in ("CSelectMusicTask", "CDifficultyTask", "CResultTask") for part in ("jackets 1 1", "typography 0 197", "names", "navigators 0 0")}
    needed |= {("CSelectMusicTask", "typography 0 232"), ("CSelectMusicTask", "typography 198 180"), ("CCustomTask", "avatars 0 0"), ("CCustomTask", "avatars 128 0"),
               ("CCustomTask", "navigators 0 0"), ("CRewardTask", "typography 0 197")}
    graphics = {k: set(re.findall(r"HD menu drawn in (C\w+): data/2d_boost/([\w/]+)", ran[k][0])) for k in ("list", "custom", "game")}
    places = {("CSelectMusicTask", "selectmusic2_eng"), ("CSelectMusicTask", "common_eng"), ("CSelectMusicTask", "menu/s_j_eng"), ("CSelectMusicTask", "menu/sort_anim_eng"),
              ("CDifficultyTask", "selectmode2_eng"), ("CDifficultyTask", "se/se0000"), ("CCustomTask", "custom2_eng"), ("CResultTask", "result_eng")}
    expect(places <= set().union(*graphics.values()), f"menu graphics are drawn in {len(places)} places {sorted(places - set().union(*graphics.values())) or ''}")
    expect(needed <= drawn, f"{len(needed)} kinds of pictures are drawn in the screens where they belong {sorted(needed - drawn) or ''}")
    print(f"     also {sorted(drawn - needed)}")
    poses = set(re.findall(r"034_seine/base.dds (e\dm\d), (?:its own|the normal) face", ran["faces"][0]))
    expect(len(poses) >= 14, f"faces: {len(poses)} pairs of eyes and mouth were shown")
    for name, what in (("off", "pictures 12 pixels beside their place"), ("other", "pictures of other songs")):
        expect(max(seen[name].worst)[0] > 50 and np.mean([w[0] > 14 for w in seen[name].worst]) > .1, f"control: {what} are noticed, {seen[name].text()}")

    # ---- 3: a pack with a pattern that is finer than any picture of the game
    fine = HERE / "fine"
    shutil.copytree(pack, fine)
    for path in (fine / "jackets/art").glob("*.png"):
        with Image.open(path) as picture:
            w, h = picture.size
        Image.fromarray(np.dstack([np.indices((h, w)).sum(0) // 2 % 2 * 255] * 3 + [np.full((h, w), 255)]).astype(np.uint8)).save(path, compress_level=1)
    for name, size, settings in (("tall", (1440, 2560), (PLAIN,)), ("wide", (3440, 1440), ("picture.wide=1",))):
        sharp = []

        def look(n, a, b, sharp=sharp):
            """How many neighbors differ strongly: only a pattern of single pixels does that."""
            with Image.open(a) as i:
                grey = np.asarray(i.convert("L")).astype(int)
            sharp.append(int((np.abs(grey[:, 2:] - grey[:, :-2]) > 150).sum()))
        log, code = run(name, 3100, "--auto", "--list", "BDDD", every=20, settings=settings, pack=fine, size=size, look=look)
        expect(well(log, code) and max(sharp) > 40000, f"{name}, {size[0]} x {size[1]}: details of single pixels are seen, {max(sharp)} edges")

    # ---- 4
    def broken(change):
        """A copy of the pack with a fault."""
        folder = HERE / f"broken-{change.__name__}"
        shutil.copytree(pack, folder)
        change(folder)
        return folder

    def edit(folder, category, what):
        """Changes the index of a category: `what(fields)` gets each line."""
        path = folder / category / "index.tsv"
        lines = [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines()]
        path.write_text("\n".join("\t".join(what(k, f)) for k, f in enumerate(lines)) + "\n", encoding="utf-8")

    def files(f):
        """Missing, damaged, cut, empty and swapped files."""
        for k, p in enumerate(sorted((f / "jackets/art").glob("*.png"))):
            if k % 5 == 0:
                p.unlink()
            elif k % 5 == 1:
                p.write_bytes(b"no picture")
            elif k % 5 == 2:
                p.write_bytes(p.read_bytes()[:p.stat().st_size // 2])
            elif k % 5 == 3:
                p.write_bytes(b"")
            else:
                Image.new("RGB", (64, 64)).save(p)

    def sums(f):
        """Made for other files of the game."""
        edit(f, "typography", lambda k, v: v if not k else [v[0], v[1][:-1] + "0123456789abcdef"[int(v[1][-1], 16) ^ 1], *v[2:]])
        shutil.rmtree(f / "jackets")

    def path(f):
        """A path that leads out of the folder: the category is not used."""
        edit(f, "avatars", lambda k, v: [*v[:6], "../../arcade.sav.png", *v[7:]] if k == 3 else v)

    def version(f):
        """A later version."""
        edit(f, "navigators", lambda k, v: v if k else ["gc-hd", "2", "navigators"])

    def foreign(f):
        """An index that is about files of another kind."""
        edit(f, "jackets", lambda k, v: ["data/boot/navigator.dat", *v[1:]] if k == 1 else v)

    def nonsense(f):
        """No index at all, a folder in its place, and one with too large numbers."""
        (f / "jackets/index.tsv").write_bytes(os.urandom(5000))
        (f / "typography/index.tsv").unlink()
        (f / "typography/index.tsv").mkdir()
        edit(f, "avatars", lambda k, v: [*v[:7], "99999999999999", *v[8:]] if k == 1 else v)
    changes = {files: ("jackets", True), sums: ("", False), path: ("avatars", False), version: ("navigators", False), foreign: ("jackets", False),
               nonsense: ("jackets", False)}
    packs = {c: broken(c) for c in changes}
    looks = {c: Compare() for c in changes}
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        ran = dict(zip(changes, pool.map(lambda c: run(f"with-{c.__name__}", 3300, "--auto", "--list", LETTERS, every=10, settings=(PLAIN,), pack=packs[c],
                                                     look=looks[c]), changes)))
    for change, (category, one) in changes.items():
        log, code = ran[change]
        said = len(re.findall(rf"HD picture {category}/.* is not used" if one else rf"HD {category} cannot be used", log))
        expect(well(log, code) and bool(said) == bool(category) and looks[change].same() and total(log, "drawn") > 20 and said <= 20,
               f"broken: {change.__doc__.split(':')[0].rstrip('.').lower()}: the game's own are shown, {looks[change].text()}; said {said} times")

    # ---- 5
    walk = "BDDTRRLUU" + "D" * 14 + ("U" * 14 + "D" * 14) * 6
    runs = {"scroll": (6500, ("--quick", "--auto", "--list", walk), ("hd.cache=16", "wide.always=1")),
            "lost": (4600, ("--quick", "--auto", "--list", walk), ("hd.drop=7", "wide.always=1")),
            "switch": (6500, ("--quick", "--auto", "--list", "BDDD" * 9, "--repeat", "CSelectMusicTask+30-33:100:1024",
                              "--panel", "UUBDDDDB" + "RRRRRR" + "DBDBDBDBDB" + "DRRRR" + "DBBB" + "UUUUUU" + "RLRLRL" + "UB"), ("wide.always=1",))}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(runs, pool.map(lambda k: run(k, runs[k][0], *runs[k][1], settings=runs[k][2], pack=pack, size=(760, 1351) if k == "scroll" else (720, 1280)), runs)))
    log, code = ran["scroll"]
    expect(well(log, code) and 8 < total(log, "most") <= 16 and total(log, "freed") > 20 and total(log, "vain") < 2 * total(log, "textures"),
           f"scrolling: {total(log, 'textures'):.0f} textures, {total(log, 'most'):.1f} MB at most of 16, {total(log, 'freed'):.0f} freed for others, "
           f"{total(log, 'vain'):.0f} read in vain")
    for name, what in (("lost", "all textures are lost every seventh frame"), ("switch", "modes, categories, memory and the pack are changed while the menu is open")):
        log, code = ran[name]
        looked = len(re.findall(r"HD pictures: \d+ jackets", log))
        expect(well(log, code) and total(log, "textures") > (1000 if name == "lost" else 10) and (looked == 1 if name == "lost" else looked > 1),
               f"{what}: it goes on, {total(log, 'textures'):.0f} textures were made, the pack was read {looked} times")

    # ---- 6
    def song(name, *settings):
        """Plays a part of a song with the same input. Returns the pictures as hashes, and the log."""
        found = {}

        def look(n, a, b):
            """Both pictures of the song."""
            found[n] = hashlib.sha1(a.read_bytes() + b.read_bytes()).hexdigest()
        log, code = run(name, 60000, "--quick", "--free", "9", every=211, pack=pack, size=(860, 360), look=look, settings=(
            "wide.always=1",
            "courses.always=1", "course.own-1=411:2 411:2 |x", "test.seed=471", "test.play=1", "test.shots=1", "test.end=3000", "picture.wide=1", *settings))
        return found, log, code
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        (without, a, x), (with_, b, y) = pool.map(lambda k: song(*k), (("song-without", "hd.mode=0"), ("song-with", "hd.mode=1")))
    expect(well(a, x) and well(b, y) and len(without) > 8 and without == with_, f"a song: {len(without)} pictures are the same in every pixel with HD pictures on")
    expect(total(b, "drawn") > 5 and not total(b, "in song"), "a song: nothing is read while it is played")
    expect("HD pictures: drawn" not in a, "switched off: no HD picture is read or drawn")
    expect(fingerprint(pack) == before, f"the {len(before)} files of the pack are untouched")

    # ---- 8 and 9
    menus(expect, well, pack)
    reload(expect, well, pack)

    if "--pack" in sys.argv:
        real_pack(expect, well)
    print(f"{faults} faults; {time.time() - clock:.0f}s")
    if not faults:
        shutil.rmtree(HERE)
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
