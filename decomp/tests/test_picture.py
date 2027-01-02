"""The larger and the smoother picture of the PC edition.

    cmake --build --preset Win32 --target gc471_pc soft9
    python decomp/tests/test_picture.py             # four minutes, all processors
    python decomp/tests/test_picture.py --loose     # only part 5, one minute
    python decomp/tests/test_picture.py --rows      # only part 6, half a minute

Draws with the software renderer `soft9`, because the pictures have to be compared pixel by pixel.

1. The same: a noted frame that is drawn again at the same size, for the same moment, must be identical to the picture
   that the game itself has drawn. In menus and in a song.
2. Smooth motion: a frame that is moved on by a whole frame is compared with the next one of the game. It has to be
   nearer to that than the old picture is, on average and in most cases. In songs, because nothing else moves on.
3. Larger: brought back to the game's size it has to show the same as the game's picture, apart from edges.
4. The pace: 100 seconds with monitors from 60 to 240 Hz. Each picture of the monitor gets its own, and the game's
   frames are never late.
5. Nothing loose: a picture that is moved on may only show what one of the game's two frames has there, or close by. A
   note beside the track, or a bar missing in the song list, is seen, although it is only a few pixels of the picture.
6. The faster display, with a graphics card whose textures have longer rows than the picture needs: the beginning of a song, with
   the player's name, is the same in every pixel. Until PC-30 the name was slanted and flat there.

That songs are judged the same meanwhile: `test_whole.py --arcade` runs without a display, so that is checked by hand, see
`AGENTS.md`.
"""
import concurrent.futures
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402

HERE = OUT / f"picture-{os.getpid()}"
BUILD = ROOT / "build/Win32"


def run(name, frames, every, *options):
    """One run with pictures. Returns its folder."""
    folder = HERE / name
    folder.mkdir(parents=True)
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    settings = [x for s in ("picture.compare=1", "list.open=0", *options) for x in ("--set", s)]
    code = subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--auto-guest", "--profile", str(folder), "--frames", str(frames),
                           "--shots", str(every), str(folder / "pictures"), *settings], env=env, cwd=folder).returncode
    log = (folder / "arcade.log").read_text(errors="replace")
    if code or "does not work" in log or "Failed" in log:
        raise SystemExit(f"{name}: exit {code}, see {folder / 'arcade.log'}")
    return folder / "pictures"


def spread(picture, choose):
    """The brightest or darkest value within 8 pixels of each."""
    for axis in (0, 1):
        for way in (1, 2, 4, 1):
            picture = choose(choose(picture, np.roll(picture, way, axis)), np.roll(picture, -way, axis))
    return picture


def loose(path):
    """How many pixels of a picture that was moved on are in neither of the game's frames around it."""
    told, now, later = (pixels(path.with_name(path.name[:6] + s + ".bmp")).astype(np.int16) for s in ("", "-game", "-next"))
    high, low = spread(np.maximum(now, later), np.maximum), spread(np.minimum(now, later), np.minimum)
    return int(((told > high + 40) | (told < low - 40)).any(2).sum())


def nothing_loose(expect):
    """Part 5: two songs with many notes that look alike, and the song list while it scrolls."""
    card = HERE / "card"
    card.mkdir()
    env = dict(game_data(), LOCALAPPDATA=str(card))
    subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--headless", "--fast", "--free", "0", "--profile", str(card), "--frames", "8000"], env=env, cwd=card)
    jobs = {"song-847": (7200, 43, "847:1", 100), "song-889": (7200, 43, "889:2", 100), "list": (5800, 5, None, 100), "control": (7200, 43, "847:1", 500)}

    def play(name):
        """One run. Returns the loose pixels of each picture of the song, or of the list."""
        frames, every, song, part = jobs[name]
        folder = HERE / name
        folder.mkdir()
        shutil.copyfile(card / "arcade.sav", folder / "arcade.sav")
        settings = ["picture.smooth=1", "picture.compare=1", f"picture.phase={part}"] + (["courses.always=1", f"course.own-1={song} {song} |x"] if song else [])
        (folder / "pc.ini").write_text("\n".join(settings) + "\n")
        subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--quick", *(["--free", "9"] if song else ["--auto", "--list", "BDDDDUUUDDDDUUU" * 9]),
                        "--frames", str(frames), "--profile", str(folder), "--shots", str(every), str(folder / "pictures")],
                       env=dict(game_data(), LOCALAPPDATA=str(folder)), cwd=folder)
        log = (folder / "arcade.log").read_text(errors="replace")
        began = re.search(rf"^ *(\d+) {'Start CGameMainTask' if song else 'List:'}", log, re.M)
        if not began or not log.rstrip().endswith("Ended"):
            return []
        gone = re.search(r"^ *(\d+) End CSelectMusicTask", log[began.end():], re.M)  # the list ends where a song is chosen
        end = int(gone[1]) if gone and not song else frames
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            return list(pool.map(loose, [p for p in sorted((folder / "pictures").glob("*-next.bmp")) if int(began[1]) + 60 * bool(song) < int(p.name[:6]) <= end]))
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        counts = dict(zip(jobs, pool.map(play, jobs)))
    for name, found in counts.items():
        some, usual = sum(n > 50 for n in found), np.median(found) if found else -1
        text = f"{len(found)} pictures of {name}: {usual:.0f} loose pixels in the usual one, more than 50 in {some}"
        if name == "list":
            expect(len(found) > 60 and not any(found), text)
        elif name == "control":                                    # five frames ahead instead of one
            expect(len(found) > 20 and usual > 50, text + ", and that has to be noticed")
        else:                                                      # scenery that the game switches on and off counts too
            expect(len(found) > 30 and usual <= 5 and some < len(found) * .3, text)


def longer_rows(expect):
    """Part 6: the beginning of a song with the usual display, with the faster one, and with that and longer rows."""
    card = OUT / "pc/card.sav"
    jobs = {"usual": (0, {}), "faster": (1, {"SOFT9_EX": "1"}), "rows": (1, {"SOFT9_EX": "1", "SOFT9_PAD": "256"})}

    def play(name):
        """One run. Returns its pictures, and what the Direct3D of the test has noted."""
        modern, extra = jobs[name]
        folder = HERE / f"rows-{name}"
        folder.mkdir()
        shutil.copyfile(card, folder / "arcade.sav")
        settings = (f"picture.modern={modern}", "picture.wide=1", "wide.width=1920", "wide.height=1080", "list.open=0", "courses.always=1",
                    "course.own-1=411:2 411:2 |x", "test.play=1", "test.seed=471", "test.end=300", "test.shots=1")
        env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}, SOFT9_LOG=str(folder / "soft9.log"), **extra)
        subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--quick", "--free", "9", "--profile", str(folder), "--shots", "25", str(folder / "pictures"),
                        *(x for s in settings for x in ("--set", s))], env=env, cwd=folder, check=True)
        log = folder / "soft9.log"
        return {p.name: pixels(p) for p in (folder / "pictures").glob("*.bmp")}, log.read_text(errors="replace") if log.exists() else ""
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(jobs, pool.map(play, jobs)))
    usual = ran["usual"][0]
    for name in ("faster", "rows"):
        found, log = ran[name]
        same = sum(k in found and np.array_equal(v, found[k]) for k, v in usual.items())
        expect(len(usual) >= 12 and same == len(usual) == len(found) and ("rows are filled up" in log) == (name == "rows"),
               f"{same} of {len(usual)} pictures of a song's beginning are the same with the faster display{' and longer rows' if name == 'rows' else ''}")


def bars(expect):
    """Part 7: a chart with the bars across the route, background pattern 3. They have a layout of corners of their own, and Windows names another one for it."""
    def play(name):
        """One run. Returns how many pictures there are, and how many were drawn again the same."""
        folder = HERE / f"bars-{name}"
        folder.mkdir()
        shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
        settings = [*{"smooth": ("picture.smooth=1",), "wide": ("picture.wide=1", "wide.width=1920", "wide.height=1080", "wide.always=1")}[name], "picture.compare=1", "picture.phase=0", "courses.always=1",
                    "course.own-1=184:3 184:3 |x", "test.play=1", "test.seed=471", "list.open=0"]
        env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
        subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--fast", "--quick", "--free", "9", "--profile", str(folder), "--frames", "5400", "--shots", "60", str(folder / "pictures"),
                        *(x for s in settings for x in ("--set", s))], env=env, cwd=folder, check=True)
        began = int(re.search(r"^ *(\d+) Start CGameMainTask", (folder / "arcade.log").read_text(errors="replace"), re.M)[1])
        pairs = [(p, p.with_name(p.name[:6] + "-game.bmp")) for p in sorted((folder / "pictures").glob("??????.bmp")) if int(p.name[:6]) > began + 900]
        pairs = [(a, b) for a, b in pairs if b.exists()]
        return len(pairs), sum(np.abs(pixels(a) - pixels(b)).max() <= 1 for a, b in pairs)
    many, same = play("smooth")
    expect(many >= 10 and many == same, f"{same} of {many} pictures of a song with bars in the background are the same when they are drawn again")


def pixels(path):
    """A picture as numbers."""
    return np.asarray(Image.open(path).convert("RGB")).astype(int)


def main():
    """Runs all parts. Returns 1 when one fails."""
    clock, faults = time.time(), []
    (HERE / "exe").mkdir(parents=True)
    shutil.copy2(BUILD / "Release/gc471_pc.exe", HERE / "exe")
    shutil.copy2(BUILD / "soft9/Release/d3d9.dll", HERE / "exe")

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {what}")
        if not true:
            faults.append(what)

    if "--rows" not in sys.argv:
        nothing_loose(expect)
    if "--loose" not in sys.argv:
        longer_rows(expect)
        bars(expect)
    if "--loose" in sys.argv or "--rows" in sys.argv:
        print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
        return int(bool(faults))
    subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--headless", "--pace", "--profile", str(HERE / "pace")], check=True)
    pace = re.findall(r"Pace at ([\d.]+) Hz: (\d+) pictures in 100 s, (\d+) missed, (\d+) twice, the game's frame late (\d+) times",
                      (HERE / "pace/arcade.log").read_text())
    expect(len(pace) == 9 and all(abs(int(n) - float(hz) * 100) <= 2 and not int(m) and not int(t) and not int(late) for hz, n, m, t, late in pace),
           f"the pace on monitors with {', '.join(p[0] for p in pace)} Hz")
    slow = {k: [float(v) for v in re.findall(r"[\d.]+", rest)] for k, rest in re.findall(r"A slow graphics card, ([\w ]+): (.*)", (HERE / "pace/arcade.log").read_text())}
    taken, unfinished, left, drawn, busy, held_up, waiting = slow["as it is"]
    expect(not unfinished and not busy and taken > 10 and left > 10 and held_up < 5 and waiting < 5 and slow["the control"][1] > 2
           and "A lost graphics card is noticed: yes" in (HERE / "pace/arcade.log").read_text(),
           f"a slow graphics card: {taken:.0f} pictures taken, none unfinished, {left:.0f} left out, a finished one held up {held_up} ms at most; the control takes "
           f"{slow['the control'][1]:.0f} unfinished ones")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        same = pool.submit(run, "same", 6000, 97, "picture.smooth=1")
        ahead = pool.submit(run, "ahead", 7000, 37, "picture.smooth=1", "picture.phase=100")
        large = pool.submit(run, "large", 5200, 260, "picture.scale=2")
        same, ahead, large = same.result(), ahead.result(), large.result()
    pairs = [(p, p.with_name(p.stem + "-game.bmp")) for p in sorted(same.glob("??????.bmp"))]
    odd = [p.stem for p, game in pairs if not np.array_equal(pixels(p), pixels(game))]
    expect(len(pairs) > 50 and not odd, f"{len(pairs) - len(odd)} of {len(pairs)} pictures drawn again are identical {odd[:5] or ''}")
    held, told = [], []
    # Only a song moves on between the game's frames. Menus stay as they are, which part 5 checks.
    songs = [int(n) for n in re.findall(r"^ *(\d+) Start CGameMainTask", (ahead.parent / "arcade.log").read_text(errors="replace"), re.M)]
    for real in sorted(ahead.glob("*-next.bmp")):
        frame = real.name[:6]
        if not songs or int(frame) < songs[0]:
            continue
        want = pixels(real)
        still = np.abs(pixels(real.with_name(f"{frame}-game.bmp")) - want).mean()
        if still > .02:
            held.append(still)
            told.append(np.abs(pixels(real.with_name(f"{frame}.bmp")) - want).mean())
    better, worse = sum(t < h * .98 for t, h in zip(told, held)), sum(t > h * 1.02 for t, h in zip(told, held))
    expect(len(held) > 50 and np.mean(told) < np.mean(held) * .8 and better > 10 * worse,
           f"the next frame foretold: error {np.mean(told):.2f} instead of {np.mean(held):.2f}, better in {better} and worse in {worse} of {len(held)}")
    apart = []
    for p in sorted(large.glob("??????.bmp")):
        big = pixels(p)
        if big.shape[0] == 2560:
            small = big.reshape(1280, 2, 720, 2, 3).mean(axis=(1, 3))
            apart.append(np.abs(small - pixels(p.with_name(p.stem + "-game.bmp"))).mean())
    expect(len(apart) > 12 and max(apart) < 4, f"{len(apart)} larger pictures show the same, {max(apart):.2f} of 255 apart at most")
    print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
    for f in HERE.rglob("*.bmp"):
        f.unlink()
    return int(bool(faults))


if __name__ == "__main__":
    os.chdir(ROOT)
    sys.exit(main())
