"""The page that finds songs: in the song list, for a course, and its pictures in windows of several shapes.

    python decomp/tests/test_finder.py             # two minutes
    python decomp/tests/test_finder.py --quick     # without the pictures

Build gc471_pc and soft9 first, and run `test_pc.py` once, whose card is used. What the page does for the queue of a room is part 14 of
`test_room.py`.

1. Letters: a search finds what the song list of the game says, and the button goes to the chosen song at once. The chosen song stays
   when it still fits, digits are text, and what was typed is still there when the page opens again.
2. Nothing fits: the button shows all songs again, and goes nowhere.
3. Favorites: the star is kept on the card, the song list knows it afterwards, and the choice shows just those.
4. Choices: difficulty and level show as many songs as the list of the game has.
5. A guest: no star, and no favorites to choose.
6. Fast: a hundred pages forth and back.
7. A chart for a course: only those that there are, the button gives it once, and going back gives nothing.
8. Pictures, with the software renderer: a wide window has the song at the left and the list at the right, all of it inside the window, in
   the usual shape, a very wide and a small one. A window that is nearly square and the page alone have the song over the list.
"""
import argparse
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image

import test_records
from test_pc import BUILD, OUT, game_data, play

EXE = os.environ.get("GC_EXE", str(BUILD / "Release/gc471_pc.exe"))                   # another build of the game, while working on it
MENU = ["--repeat", "CSelectMusicTask+30-33:100:1024"]                 # the key for the menu, again and again
FIND = "DB"                                                            # from the menu to the page


def job(name, letters, *more, card=OUT / "pc/card.sav", frames=4000, ini=""):
    """A run that opens the page and follows the letters."""
    who = ["--auto"] if card else ["--auto-guest"]
    return f"finder-{name}", EXE, frames, ["--quick", *who, "--list", "U" * 60, *MENU, "--panel", FIND + letters, *more], card, ini


def solo(expect):
    """Parts 1 to 7."""
    course = "DDDDB" "LDB" "B"                                         # from the menu to the page, for a new course of the player
    jobs = [job("letters", "masakiDB"), job("stays", "masakiDD" + "\b" * 6 + "B"), job("digits", "17B"), job("again", "masakiDDM" + "BB"),
            job("none", "zzzq9BB"), job("none-only", "zzzq9B"), job("star", "DD*DD*UU*MM"), job("marked", "DD*DDD*" + "U" * 6 + "RB" + "DDB"), job("hard", "URRRBDDDB" + "DB"),
            job("level", "URRRRB" + "U" + "B" + "DB"), job("guest", "*URB" + "DB", card=None), job("fast", "R" * 80 + "L" * 90 + "R" * 3 + "B", frames=4700)]
    jobs += [(f"finder-{n}", EXE, 4000, ["--quick", "--auto", "--list", "U" * 60, *MENU, "--panel", course + w], OUT / "pc/card.sav", "")
             for n, w in (("chart", "17k" "B" "LLLRRRRRR" "B"), ("chart-back", "17k" "B" "MMM"))]
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        runs = {r[0][7:]: r for r in pool.map(play, jobs)}
    songs = test_records.catalog()
    logs = {n: r[3] for n, r in runs.items()}
    for n, (_, code, _, text) in runs.items():
        expect(code == 0 and text.rstrip().endswith("Ended") and "Failed" not in text, f"{n}: ends cleanly, exit {code}")
    found = {n: [tuple(map(int, f)) for f in re.findall(r"Found: song (\d+), one of (\d+)", t)] for n, t in logs.items()}

    def after(n):
        """What the song list shows once the page is gone: song, whether it is a favorite, and rows of favorites."""
        text = logs[n]
        at = max(text.rfind("Found:"), text.rfind("Favorite:"))
        return [(int(a), b == "favorite", int(c)) for a, b, c in re.findall(r"List: tab \d+, row (\d+), (favorite|no favorite), (\d+) rows", text[at:])]
    one = found["letters"]
    expect(len(one) == 1 and 1 < one[0][1] < 40 and after("letters")[0][0] == one[0][0], f"letters: the button goes to the second of them at once: {one}")
    stays = found["stays"]
    every = stays[0][1] if stays else 0
    expect(len(stays) == 1 and 870 < every < 900 and stays[0][0] not in (one[0][0], 0), f"the chosen song stays when the letters are taken back: {stays}")
    expect(len(found["digits"]) == 1 and found["digits"][0][1] < 10, f"digits are text: {found['digits']}")
    expect(len(found["again"]) == 1 and found["again"][0] == (stays[0][0], one[0][1]), f"the page opens again with the letters and the song: {found['again']}")
    expect(found["none"] and found["none"][0][1] == every and not found["none-only"], f"nothing fits: the button shows all again and goes nowhere: {found['none']}")
    stars = [(int(s), w) for s, w in re.findall(r"Favorite: song (\d+) (added|removed)", logs["star"])]
    expect(len(stars) == 3 and stars[0][1:] == stars[1][1:] == ("added",) and stars[2] == (stars[0][0], "removed"), f"the star is set and taken back: {stars}")
    expect(after("star") and after("star")[-1][2] > 0 and read_marks(OUT / "pc/finder-star/arcade.sav") == {stars[1][0]}, f"the song list and the card know it: {after('star')[-1:]}")
    marked = [int(s) for s in re.findall(r"Favorite: song (\d+) added", logs["marked"])]
    expect(len(marked) == 2 and found["marked"] == [(marked[1], 2)], f"two favorites, and only those: {found['marked']} of {marked}")
    expect(after("marked") and after("marked")[0][:2] == (marked[1], True), "and the list stands on it, with its star")
    expect(found["hard"] and found["hard"][0][1] == every, f"every song has Hard: {found['hard']}")
    top = {s for s, (kind, levels, names) in songs.items() if kind not in (3, 5, 6, 7) and any(n and min(v, 15) == 15 for n, v in zip([names[0], names[1], names[2], names[3]], levels))}
    expect(found["level"] and 0 < found["level"][0][1] <= len(top) and found["level"][0][0] in top, f"level 15: {found['level']}, {len(top)} in the game's list")
    expect("Favorite:" not in logs["guest"] and found["guest"] and found["guest"][0][1] == every, f"a guest marks nothing: {found['guest']}")
    expect(len(found["fast"]) == 1 and found["fast"][0][1] == every, f"a hundred pages forth and back: {found['fast']}")
    picks = re.findall(r"Picked: song (\d+) (\d+), one of (\d+)", logs["chart"])
    ini = dict(x.split("=", 1) for x in (OUT / "pc/finder-chart/pc.ini").read_text().splitlines() if "=" in x)
    expect(len(picks) == 1 and ini.get("course.own-1", "").startswith(f"{picks[0][0]}:{picks[0][1]} |"), f"a chart for a course, once: {picks}, {ini.get('course.own-1')}")
    hardest = max(d for d in range(4) if picks and songs[int(picks[0][0])][2][d]) if picks else -1
    expect(picks and int(picks[0][1]) in (hardest, 2), f"not further than the hardest one that there is: {picks}")
    expect("Picked:" not in logs["chart-back"], "going back gives nothing")


def read_marks(card):
    """The favorites on a card."""
    data = card.read_bytes()
    rows = test_records.tables(data)
    return {s for (s, d), at in rows[5].items() if d == 0 and int.from_bytes(data[at + 0x4C:at + 0x50], "little") == 1}


def picture(name, size, letters):
    """The page in a window of this size, or alone. Returns the picture."""
    folder = OUT / "finder" / name
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    for frame in (3900, 7800, 15600):                                  # on a busy computer the song list is ready later, and nothing is drawn before
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        shutil.copyfile(EXE, folder / "gc471_pc.exe")
        shutil.copyfile(BUILD / "soft9/Release/d3d9.dll", folder / "d3d9.dll")
        shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
        sets = [f"test.from={frame - 1}"] + ([] if not size else ["picture.wide=1", f"wide.width={size[0]}", f"wide.height={size[1]}", "wide.always=1"])
        subprocess.run([str(folder / "gc471_pc.exe"), "--fast", "--quick", "--auto", "--profile", str(folder), "--frames", str(frame + 2), "--shots", str(frame), str(folder),
                        "--list", "U" * 400, *MENU, "--panel", letters, *[x for s in sets for x in ("--set", s)]], env=env, cwd=folder, check=True, timeout=900)
        shot = folder / (f"{frame:06d}-wide.bmp" if size else f"{frame:06d}.bmp")
        if shot.exists():
            break
    with Image.open(shot) as image:
        image = image.convert("RGB")
        image.save(folder / "preview.png")
        return image


def cursor(image, scale):
    """Places of the orange tip of the cursor: a full triangle, in pixels of the page. Left edges are in the first column."""
    r, g, b = np.asarray(image).astype(int).transpose(2, 0, 1)
    orange = (r > 230) & (g > 110) & (g < 200) & (b < 90)
    size = max(3, int(14 * scale))
    high = np.array([np.convolve(c, np.ones(size), "valid") for c in orange.T]).T >= size * .95
    ys, xs = np.nonzero(high)
    return xs / scale, ys / scale + 7


def pictures(expect):
    """Part 8."""
    shapes = {"wide": (1920, 1080), "wider": (3440, 1440), "small": (1280, 720), "square": (1000, 900), "alone": None}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        drawn = dict(zip(shapes, pool.map(lambda n: picture(n, shapes[n], FIND + "DDD"), shapes)))
    for name, size in shapes.items():
        image = drawn[name]
        scale = image.height / 1280
        width = image.width / scale
        expect(image.size == (size or (720, 1280)), f"{name}: {image.size}")
        xs, ys = cursor(image, scale)
        if width >= 1500:                                              # the fourth line of the list at the right
            everything = min(width - 96, 2080)
            x, y = width / 2 - everything / 2 + everything * .41 - 23, 295 + 3 * 69 + 31
            jacket = np.asarray(image.crop([int(v * scale) for v in (width / 2 - everything / 2 + everything * .1875 - 190, 210, width / 2 - everything / 2 + everything * .1875 + 190, 590)]))
        else:
            x, y = width / 2 - 360 + 37, 439 + 3 * 64 + 29
            jacket = np.asarray(image.crop([int(v * scale) for v in (width / 2 - 360 + 70, 260, width / 2 - 360 + 200, 392)]))
        near = (abs(xs - x) < 20) & (abs(ys - y) < 24)
        expect(near.any(), f"{name}: the cursor is at the fourth song")
        expect(jacket.std() > 25 and len(np.unique(jacket.reshape(-1, 3), axis=0)) > 400, f"{name}: the jacket is there, deviation {jacket.std():.0f}")
        edges = np.asarray(image)[int(140 * scale):int(1140 * scale), [1, -2]].astype(int)
        expect(abs(np.diff(edges, axis=0)).max() < 14, f"{name}: nothing reaches the edge of the window")


def main():
    """Runs the test. Exit code 1 with a fault."""
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--quick", action="store_true", help="without the pictures")
    options = options.parse_args()
    faults = []

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        if not true:
            faults.append(what)
    solo(expect)
    if not options.quick:
        pictures(expect)
    print(f"{len(faults)} faults")
    sys.exit(bool(faults))


if __name__ == "__main__":
    main()
