"""Draw the PC menus with soft9. Run after test_pc.py, with gc471_pc and soft9 built."""
import os
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image
from test_pc import BUILD, OUT, game_data


def check(name, image):
    """Check the heading and the focused row at the destination of each walk."""
    assert image.size == (720, 1280), (name, image.size)
    # The pause has four lines, with "Practice this part".
    title = {"pause": (510, 405, 650, 453), "practice": (520, 852, 705, 884)}.get(name, (480, 40, 710, 80))
    assert np.count_nonzero(np.asarray(image.crop(title).convert("RGB")).min(axis=2) > 215) > 70, (name, "missing heading")
    # The cursor is orange. The clear count in Records sits on a pink strip.
    targets = {"options": (535, 368, 580, 388), "pause": (515, 465, 575, 493),
               "picture": (535, 230, 580, 250), "finder": (30, 700, 72, 748),
               "courses": (30, 240, 72, 290), "missions": (30, 260, 72, 320),
               "records": (165, 330, 215, 355)}
    if name in targets:
        r, g, b = np.asarray(image.crop(targets[name]).convert("RGB")).T
        if name == "records":
            assert np.count_nonzero((r > 190) & (g < 90) & (b > 120)) > 800, "missing clear count"
        else:
            assert np.count_nonzero((r > 210) & (g < 200) & (b < 95)) > 40, (name, "missing cursor")
    if name == "options":
        assert image.crop((580, 990, 690, 1100)).convert("L").getextrema()[0] < 75, "missing navigator"
    if name == "timing":
        assert image.getpixel((100, 520))[0] < 80, "missing calibration panel"


def capture(name, commands):
    """Stop on one menu with a copy of the test card. Capture the actual back buffer."""
    folder = OUT / "menu-style" / name
    folder.mkdir(exist_ok=True, parents=True)
    exe = folder / "gc471_pc.exe"
    shutil.copyfile(BUILD / "Release" / exe.name, exe)
    shutil.copyfile(BUILD / "soft9/Release/d3d9.dll", folder / "d3d9.dll")
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    (folder / "pc.ini").write_text("picture.scale=1\n")
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    if name in ("pause", "practice"):
        frame, play = 5000, ["--free", "1", "--repeat", "CGameMainTask+600-603:900:1024"]
    else:
        frame, play = 3650, ["--auto", "--list", "U" * 60, "--repeat", "CSelectMusicTask+30-33:100:1024"]
    shot = folder / f"{frame:06d}.bmp"
    shot.unlink(missing_ok=True)
    subprocess.run([str(exe), "--fast", "--quick", "--profile", str(folder), "--frames", str(frame+2),
                    "--shots", str(frame), str(folder), *play, "--panel", commands], env=env, cwd=folder, check=True, timeout=180)
    with Image.open(shot) as image:
        image.save(folder / "preview.png")
        check(name, image)
        print(name, image.size, flush=True)


if __name__ == "__main__":
    menus = {"options": "DDDDDDDBDDDD", "pause": "", "practice": "DDB", "records": "DDB", "finder": "DBDDDD",
             "missions": "DDDBD", "courses": "DDDDBD", "picture": "DDDDDDDBDDDB", "timing": "DDDDDDDBBB",
             "sound": "DDDDDDDBDDDDBDD", "exclusive": "DDDDDDDBDDDDBDDB",
             "display": "DDDDDDDBDDDBDDDDD", "link": "DDDDDB"}
    for menu in sys.argv[1:] or menus:
        capture(menu, menus[menu])
