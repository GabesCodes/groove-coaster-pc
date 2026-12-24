"""The larger and the smoother picture of the PC edition.

    cmake --build --preset Win32 --target gc471_pc soft9
    python decomp/tests/test_picture.py             # four minutes, all processors

Draws with the software renderer `soft9`, because the pictures have to be compared pixel by pixel.

1. The same: a noted frame that is drawn again at the same size, for the same moment, must be identical to the picture
   that the game itself has drawn. In menus and in a song.
2. Smooth motion: a frame that is moved on by a whole frame is compared with the next one of the game. It has to be
   nearer to that than the old picture is, on average and in most cases.
3. Larger: brought back to the game's size it has to show the same as the game's picture, apart from edges.
4. The pace: 100 seconds with monitors from 60 to 240 Hz. Each picture of the monitor gets its own, and the game's
   frames are never late.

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

    subprocess.run([str(HERE / "exe/gc471_pc.exe"), "--headless", "--pace", "--profile", str(HERE / "pace")], check=True)
    pace = re.findall(r"Pace at ([\d.]+) Hz: (\d+) pictures in 100 s, (\d+) missed, (\d+) twice, the game's frame late (\d+) times",
                      (HERE / "pace/arcade.log").read_text())
    expect(len(pace) == 9 and all(abs(int(n) - float(hz) * 100) <= 2 and not int(m) and not int(t) and not int(late) for hz, n, m, t, late in pace),
           f"the pace on monitors with {', '.join(p[0] for p in pace)} Hz")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        same = pool.submit(run, "same", 6000, 97, "picture.smooth=1")
        ahead = pool.submit(run, "ahead", 7000, 59, "picture.smooth=1", "picture.phase=100")
        large = pool.submit(run, "large", 5200, 260, "picture.scale=2")
        same, ahead, large = same.result(), ahead.result(), large.result()
    pairs = [(p, p.with_name(p.stem + "-game.bmp")) for p in sorted(same.glob("??????.bmp"))]
    odd = [p.stem for p, game in pairs if not np.array_equal(pixels(p), pixels(game))]
    expect(len(pairs) > 50 and not odd, f"{len(pairs) - len(odd)} of {len(pairs)} pictures drawn again are identical {odd[:5] or ''}")
    held, told = [], []
    for real in sorted(ahead.glob("*-next.bmp")):
        frame = real.name[:6]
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
