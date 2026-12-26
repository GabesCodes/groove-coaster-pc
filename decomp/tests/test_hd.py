"""HD pictures in the menus: that they are at the right place, belong to the right thing, and never do any harm.

    python decomp/tests/test_hd.py              # five minutes
    python decomp/tests/test_hd.py --pack <HD>  # with a real pack too

Needs the test renderer in `build/Win32/soft9`, see AGENTS.md. Makes a pack of its own from the files of the game: every picture is
the game's own, twice or three times as large. So in a window of 720 x 1280 pixels the menus must look exactly as without a pack, and any
picture at a wrong place, of another song or with a wrong face is seen at once. Each run saves both pictures of the same frame. They are
not equal in every pixel: small jackets, which the game draws scaled down, are smoother, and a navigator who fades in has one face and
not one over the other. That makes at most 12 of 255 in a block of 40 x 40 pixels.

1. Song list, difficulty, result, customizing and all faces of the navigators look the same, and the better pictures were really drawn.
2. Controls: a pack that is off by some pixels, and one with the pictures of other songs, are noticed.
3. In a larger window the better pictures are really seen with more detail, also without the wide picture.
4. Broken packs: missing and damaged files, wrong sizes, wrong marks, paths that lead out of the folder, another version. The rest
   of the pack goes on, and the game's own pictures are shown.
5. The budget is kept while the list runs through many songs. Switching, reloading and losing all textures do no harm.
6. A song looks the same with and without a pack, and nothing is read while it is played.
7. Without a pack, and with HD pictures off, nothing of it is there. The files of the pack and of the game are the same afterwards.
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
from hd_pack import JACKET, ROOT, Game  # noqa: E402

HERE = OUT / f"hd-{os.getpid()}"
BUILD = ROOT / "build/Win32"
FIELDS = ((0, 197, 374, 34), (198, 0, 314, 34), (0, 232, 374, 24), (198, 180, 314, 16))
PARTS = ((0, 0, 128, 128), (128, 32, 60, 60), (128, 0, 32, 32))
FACES = 34                                                             # navigators from here on in part 1: Seine, with a face of her own
EYES = [(0, 0), (180, 0), (360, 0), (540, 0), (720, 0), (0, 360)]
MOUTHS = [(0, 180), (180, 180), (360, 180), (540, 180), (720, 180)]
STATES = {(e, m) for row in ((5, 0, 1, 1, 0), (1, 1, 1, 1, 0), (1, 1, 1, 1, 4), (2, 0, 3, 2, 3), (3, 3, 2, 2, 3), (4, 4, 1, 1, 4))
          for e in row[:2] for m in row[2:]}
FACE_AT = {33: (493, 805)}                                             # facePlaces of selectgame.cpp, by id


def over(low, high):
    """A picture with alpha over another one, as the graphics card mixes the two one after the other over the same background."""
    a, b = low.astype(float) / 255, high.astype(float) / 255
    alpha = b[:, :, 3:] + a[:, :, 3:] * (1 - b[:, :, 3:])
    color = (b[:, :, :3] * b[:, :, 3:] + a[:, :, :3] * a[:, :, 3:] * (1 - b[:, :, 3:])) / np.maximum(alpha, 1e-6)
    return np.rint(np.concatenate((color, alpha), 2) * 255).astype(np.uint8)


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

    def save(job):
        """Writes a picture, each pixel `by` times."""
        path, pixels, by = job
        Image.fromarray(np.ascontiguousarray(pixels).repeat(by, 0).repeat(by, 1)).save(path, compress_level=1)
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        list(pool.map(save, saves))
    return {k: len(v) for k, v in lines.items()}


def run(name, frames, *options, every=0, settings=(), pack=None, size=(720, 1280), look=None):
    """One run. `look(frame, better, game)` gets both pictures of a frame, which are deleted then. Returns the log and the exit code."""
    if shutil.disk_usage(OUT).free < 5 << 30:
        raise SystemExit("There is too little room on the disk")
    folder = HERE / name
    (folder / "p").mkdir(parents=True)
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

    def __init__(self):
        """Nothing is compared yet."""
        self.worst = []

    def __call__(self, frame, better, usual):
        """Compares two files. For run()."""
        with Image.open(better) as a, Image.open(usual) as b:
            a, b = (np.asarray(i.convert("RGB")).astype(int) for i in (a, b))
        difference = np.abs(a - b).mean(2).reshape(32, 40, 18, 40).mean((1, 3))
        self.worst.append((float(difference.max()), frame, [int(v) * 40 for v in np.unravel_index(difference.argmax(), difference.shape)]))

    def same(self):
        """Whether the pictures are the same, see above."""
        return max(self.worst)[0] < 12 and np.median([w[0] for w in self.worst]) < 1

    def text(self):
        """The result in words."""
        value, frame, (y, x) = max(self.worst)
        return f"{len(self.worst)} pictures, {value:.2f} of 255 apart at most, frame {frame} at {x}, {y}"


PLAIN = "picture.wide=0"
LETTERS = "BDDTRRLUUDDDDDDDDDDDDB"
CUSTOM = ("--repeat", "-CCustomTask:60:16", "--repeat", "CCustomTask+40-60000:14:2")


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
    before = fingerprint(pack)
    print(f"     a pack of {counts}, {sum(p.stat().st_size for p in pack.rglob('*.png')) >> 20} MB", flush=True)
    for name, options in (("off", {"shift": 12}), ("other", {"swap": True})):
        make_pack(HERE / name, sheets, **options)

    # ---- 1 and 2
    seen = {k: Compare() for k in ("list", "faces", "custom", "game", "off", "other")}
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
                              "--panel", "UUBDDDDB" + "RRRRRR" + "DBDBDBDB" + "DRRRR" + "DBBB" + "UUUUUU" + "RLRLRL" + "UB"), ("wide.always=1",))}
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

    # ---- a real pack
    if "--pack" in sys.argv:
        real = pathlib.Path(sys.argv[sys.argv.index("--pack") + 1]).resolve()
        sets = {"real-list": (3700, 5, ("--auto", "--list", LETTERS), ()), "real-custom": (4000, 10, CUSTOM, ("menu.limits=0",)),
                "real-faces": (6000, 4, faces, ("hd.faces=108", f"hd.navigator={FACES - 1}"))}
        looks = {k: Compare() for k in sets}
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            ran = dict(zip(sets, pool.map(lambda k: run(k, sets[k][0], *sets[k][2], every=sets[k][1], settings=(PLAIN, *sets[k][3]), pack=real, look=looks[k]), sets)))
        for name, (log, code) in ran.items():
            there = re.search(r"HD pictures: (\d+) jackets, (\d+) letterings, (\d+) of navigators, (\d+) of avatars", log)
            lines = [len((real / k / "index.tsv").read_text(encoding="utf-8").splitlines()) - 1 if (real / k).exists() else 0
                     for k in ("jackets", "typography", "navigators", "avatars")]
            expect(there and [int(n) for n in there.groups()] == lines and "cannot be used" not in log, f"{name}: all of the pack is used, {lines}")
            expect(well(log, code) and not total(log, "failed") and max(looks[name].worst)[0] < 30 and np.median([w[0] for w in looks[name].worst]) < 12,
                   f"{name}: like the game's own, only better, {looks[name].text()}; {total(log, 'textures'):.0f} textures")
    print(f"{faults} faults; {time.time() - clock:.0f}s")
    if not faults:
        shutil.rmtree(HERE)
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
