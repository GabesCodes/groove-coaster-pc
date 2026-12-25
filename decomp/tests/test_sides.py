"""The start with the card, the previews of the song list, and the sides of the window in the PC edition.

    python decomp/tests/test_sides.py             # 1 minute

Build gc471_pc first. Three parts:

1. The start: a player who presses the button all the time plays with his card. A guest has to say no to it first, and
   leaves the card alone.
2. The previews: in real time, going through the song list never holds the game, and every preview still plays.
3. The sides: they show the song, the course and the player that the game has, fit windows of any size, leave the
   picture alone, and a game with them leaves the same card as one without.
"""
import concurrent.futures
import pathlib
import re
import shutil
import struct
import subprocess
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, game_data, play  # noqa: E402

COURSE = "courses.always=1\ncourse.own-1=65:1 3:0 |My evening"
LINE = re.compile(r"Sides: picture (\d+), song (-?\d+), difficulty (-?\d+), (\w+), course song (\d+) of (\d+), (\d+) missions")


def size(w, h):
    """Options that have the program paint the sides for a window of this size and save them."""
    return ["--set", f"sides.width={w}", "--set", f"sides.height={h}"]


def picture(path):
    """Reads a picture of the test as rows of blue, green, red."""
    data = path.read_bytes()
    w, h = struct.unpack_from("<ii", data, 18)
    return np.frombuffer(data, np.uint8, offset=54).reshape(abs(h), w, 4)[:, :, :3]


def through_list(exe, card):
    """Goes down the song list in real time. Returns the log."""
    folder = OUT / "pc/previews"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    shutil.copyfile(card, folder / "arcade.sav")
    subprocess.run([exe, "--headless", "--quick", "--auto", "--profile", str(folder), "--frames", "5000", "--set", "preview.log=1", "--set", "list.open=0",
                    "--list", "B" + "D" * 30], env=dict(game_data(), LOCALAPPDATA=str(folder)), cwd=folder, timeout=170)
    return (folder / "arcade.log").read_text(errors="replace")


def main():
    """Runs the test. Exit code 1 with a fault."""
    exe, faults = str(BUILD / "Release/gc471_pc.exe"), 0

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    play(("sides-new", exe, 15500, ["--free", "1"], None))
    card = OUT / "pc/sides.sav"
    shutil.copyfile(OUT / "pc/sides-new/arcade.sav", card)
    text = through_list(exe, card)                                     # alone, because it measures time
    slow = re.findall(r"Slow frame: (\d+) ms in CSelectMusicTask", text)
    expect(not slow and text.count("Preview: ") >= 20, f"the list never halts: {slow or 'no slow frame'}, {text.count('Preview: ')} files opened beside it")

    # Reading a card brings its number of trophies up to date. The guest gets one where that has been done, so that
    # nothing at all may change.
    play(("sides-read", exe, 4000, ["--auto"], card))
    counted = OUT / "pc/sides-counted.sav"
    shutil.copyfile(OUT / "pc/sides-read/arcade.sav", counted)
    jobs = [("sides-course", exe, 24000, ["--free", "1", *size(3440, 1440)], card, COURSE),
            ("sides-without", exe, 24000, ["--free", "1"], card, COURSE),
            ("sides-off", exe, 14000, ["--free", "1", *size(1920, 1080)], card, "window.sides=0"),
            ("sides-guest", exe, 14000, ["--free", "1", "--auto-guest", *size(1920, 1080)], counted),
            ("sides-tall", exe, 6000, ["--free", "1", *size(720, 1280)], card),
            ("sides-small", exe, 6000, ["--free", "1", *size(1024, 768)], card),
            ("start-hasty", exe, 4000, ["--repeat", "-CCustomTask:6:16", *size(1920, 1080)], card)]
    with concurrent.futures.ThreadPoolExecutor(7) as pool:
        runs = {r[0]: r for r in pool.map(play, jobs)}
    bad = [(n, r[1]) for n, r in runs.items() if r[1] != 0 or not r[3].rstrip().endswith("Ended") or "Failed" in r[3]]
    expect(not bad, f"{len(runs)} runs end cleanly {bad or ''}")
    seen = {n: LINE.findall(r[3]) for n, r in runs.items()}

    expect(any(s == "CCustomTask" for _, s in runs["start-hasty"][2]) and seen["start-hasty"][-1][3] == "card",
           "a hasty player begins with his card")
    guests = {s[3] for s in seen["sides-guest"]}
    expect(guests == {"nobody", "guest"}, f"a guest is one after saying no: {guests}")
    expect((OUT / "pc/sides-guest/arcade.sav").read_bytes() == counted.read_bytes(), "and the card stays as it was")

    songs = [s[1:3] + s[4:6] for s in seen["sides-course"] if s[1] != "-1"]
    expect([s for s in songs if s[1] != "-1"][:2] == [("65", "1", "0", "2"), ("3", "0", "1", "2")], f"song, difficulty and course: {songs}")
    expect(not seen["sides-off"] and not seen["sides-tall"], "none when they are off, or when the window has no room")

    def same(a, b):
        """Bytes in which two cards differ. The times of the plays are among them."""
        a, b = ((OUT / "pc" / n / "arcade.sav").read_bytes() for n in (a, b))
        return len(a) != len(b), sum(x != y for x, y in zip(a, b))

    differ = same("sides-course", "sides-without")
    expect(not differ[0] and differ[1] <= 64, f"the card is the same as without them, but for the times: {differ[1]} bytes")
    for name, w, h in (("sides-course", 3440, 1440), ("sides-guest", 1920, 1080), ("sides-small", 1024, 768)):
        wide = h * 720 // 1280
        left, right = (w - wide) // 2, (w - wide) // 2 + wide
        paths = sorted((OUT / "pc" / name).glob("sides-*.bmp"))
        whole = [picture(p) for p in paths]
        expect(whole and all(p.shape[:2] == (h, w) and (p[:, left:right] == 128).all() for p in whole), f"{w} x {h}: the game's picture is left alone")
        full = whole[2]                                                # the first one with a song
        expect(full[:, :left].std() > 5 and full[:, right:].std() > 5 and not (full[:, [0, left - 1, right, w - 1]] == 128).all(axis=(0, 2)).any(),
               f"{w} x {h}: both sides are filled")
    print(f"{faults} faults")
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
