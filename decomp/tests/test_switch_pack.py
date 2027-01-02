"""The PC edition's optional folder with the Switch songs (`port/pc/pack.cpp`): the game is the same without it.

    python decomp/tests/test_game_lists.py                   # with a small folder made of the game's own 4.71 files
    python decomp/tests/test_game_lists.py --covers          # only the covers
    python decomp/tests/test_game_lists.py --pack <folder>   # also loads every new chart of a real one

Build gc471_pc and gc471_arcade first. Without a display. Shows:

1. Without the folder nothing is added, and the card is as long as ever.
2. With it a new song can be played with a new avatar and navigator. The card `arcade.sav` has nothing of that, and
   `switch.sav` has all of it.
3. The card goes on without the folder, also in the arcade program, and leaves `switch.sav` alone. With the folder again
   the scores and the avatar are back, unless the player has chosen another one in between.
4. A folder that is damaged, of another format or gone is left out as a whole. A damaged `switch.sav` is set aside, and a
   new card does not get the scores of the old one.
5. Link Play: a friend without the folder can see a play with a new avatar, and is told when the song itself is missing.
6. Covers in full size, which the folder brings: the wide song list shows them whatever is chosen for HD pictures, unless a
   pack has something better for that song. Without them, or with an index that makes no sense, it shows the sheet. Needs `soft9`.
"""
import argparse
import concurrent.futures
import io
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402
import game_lists  # noqa: E402

HERE, BUILD = OUT / "switch-pack", ROOT / "build/Win32/Release"
PC, ARCADE = BUILD / "gc471_pc.exe", BUILD / "gc471_arcade.exe"
SONG, AVATAR, NAVIGATOR = 1001, 1005, 1002          # of the small folder
HEAD = struct.Struct("<8sI" + "iiHHHxx" * 2 + "I")  # switch.sav: mark, size of a line, the choice without and with the folder, lines


def small_pack(out):
    """A folder with one song, avatar and navigator, which are those of the game under other names and ids."""
    data = pathlib.Path(game_data()["GC471_GAME_DIR"]) / "data"
    for folder in ("boot", "stage/2d", "stage/sound", "model", "sound", "2d_boost/avatar", "2d_boost/navigator"):
        (out / folder).mkdir(parents=True)
    x = next(s for s in game_lists.table(data / "boot/stage_param.dat", game_lists.PC_SONG) if s["id"] == 65)
    for i, name in enumerate(x["chart"]):
        for ending in ("", "_ext", "_clip"):
            if name and (data / "stage" / f"{name}{ending}.dat").exists():
                shutil.copyfile(data / "stage" / f"{name}{ending}.dat", out / "stage" / f"ww_test{i}{ending}.dat")
    for ending in ("menu", "start"):
        shutil.copyfile(data / "stage/2d" / f"{x['art']}_{ending}.dds", out / "stage/2d" / f"ww_test_{ending}.dds")
    shutil.copyfile(data / "stage/sound" / f"{x['folder']}{x['music'][0]}_BGM.wav", out / "stage/sound/ww_test_BGM.wav")
    (out / "stage/sound/ww_silence_SHOT.wav").write_bytes(game_lists.wav(bytes(44100 * 4 * 200), 2))
    x |= dict(id=SONG - 1000, art="test", guest="", folder="test", variant="", chart=[c and f"sw_test{i}" for i, c in enumerate(x["chart"])])
    songs = [game_lists.song_row(x)]
    a = next(s for s in game_lists.table(data / "boot/player.dat", game_lists.PC_AVATAR) if s["id"] == 0)
    for f in filter(None, a["files"]):
        shutil.copyfile(data / "model" / f, out / "model" / f"ww_{f}")
    shutil.copyfile(data / "2d_boost/avatar" / f"{a['key']}.dds", out / "2d_boost/avatar/ww_test.dds")
    avatars = [game_lists.avatar_row(a | dict(id=AVATAR - 1000, key="test", name_en="TEST AVATAR"))]
    n = next(s for s in game_lists.table(data / "boot/navigator.dat", game_lists.PC_NAVIGATOR) if s["id"] == 0)
    there, here = data / "2d_boost/navigator" / f"001_{n['key']}", out / "2d_boost/navigator" / f"{NAVIGATOR + 1}_ww_test"
    here.mkdir()
    for f in ("base.dds", "face.dds"):
        shutil.copyfile(there / f, here / f)
    shutil.copyfile(data / "2d_boost/navigator" / f"{n['icon']}.dds", out / f"2d_boost/navigator/ww_{NAVIGATOR - 1000:03d}.dds")
    row = dict(id=NAVIGATOR - 1000, key="test", name="TEST", name_en="TEST", artist="", artist_en="", face=1, note="", note_en="")
    for name, rows in (("stage_param.dat", songs), ("player.dat", avatars), ("navigator.dat", [game_lists.navigator_row(row, 1)])):
        (out / "boot" / name).write_bytes(len(rows).to_bytes(2, "big") + b"".join(rows))
    (out / "faces.txt").write_text(f"{NAVIGATOR} 483 806\n")
    (out / "sound/VoiceList.csv").write_bytes(b"\r\nww_test/en_navi_ww_test_mode_00.wav, 80, 0, 0,\r\n\r\n")   # with empty lines on purpose
    (out / "pack.ini").write_text("format=1\n")
    return out


def play(name, pack=None, card=None, args=("--free", "1"), exe=PC, frames=30000, ini="", keep=("arcade.sav", "switch.sav")):
    """One run in a new folder, with the card of the folder `card`. Returns the folder, the exit code and the log."""
    folder = HERE / name
    folder.mkdir()
    for file in keep if card else ():
        if (card / file).exists():
            shutil.copyfile(card / file, folder / file)
    (folder / "pc.ini").write_text(ini)
    env = {k: v for k, v in game_data().items() if k != "GC_SWITCH_DIR"} | {k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}
    if pack:
        env["GC_SWITCH_DIR"] = str(pack)
    try:
        code = subprocess.run([str(exe), "--headless", "--fast", "--profile", str(folder), "--frames", str(frames), *args], env=env, cwd=folder,
                              timeout=240, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    log = folder / "arcade.log"
    return folder, code, log.read_text(errors="replace") if log.exists() else ""


def choices(folder):
    """What `switch.sav` says: avatar and navigator without and with the folder, the last song, and the songs that were
    played: a line of the kind 6, `REC_CHART`, with a number of plays."""
    data = (folder / "switch.sav").read_bytes()
    head = HEAD.unpack_from(data)
    size, count = head[1], head[-1]
    lines = [struct.unpack_from("<iii4x36xi", data, HEAD.size + size * i) for i in range(count)]
    return dict(without=(head[2], head[3]), chosen=(head[7], head[8]), last=head[10], songs={song for kind, song, _, plays in lines if kind == 6 and plays})


def choose(folder, avatar, navigator):
    """Chooses an avatar and a navigator, as the customize screen would."""
    data = bytearray((folder / "switch.sav").read_bytes())
    struct.pack_into("<ii", data, 28, avatar, navigator)
    (folder / "switch.sav").write_bytes(data)


def songs_in(log):
    """How many songs can be played."""
    found = re.search(r"(\d+) songs can be played", log)
    return int(found[1]) if found else -1


def cover_in(folder, color, mark=None):
    """Puts a cover of one color for the song of the small folder into `HD/jackets` of a folder."""
    from PIL import Image
    data = (HERE / "small/stage/2d/ww_test_menu.dds").read_bytes()
    mark = mark or f"512x256-{zlib.crc32(b''.join(data[128 + 2048 * y:128 + 2048 * (y + 1)] for y in range(1, 256, 4))):08x}"
    (folder / "HD/jackets/art").mkdir(parents=True)
    Image.new("RGB", (672, 672), color).save(folder / "HD/jackets/art/test.png")
    (folder / "HD/jackets/index.tsv").write_text(f"gc-hd\t1\tjackets\ndata/stage/2d/ww_test_menu.dds\t{mark}\t1\t1\t196\t196\tart/test.png\t672\t672\tsmooth\t\n")
    return folder


def cover_seen(name, pack, card, *sets):
    """The color in the middle of the cover in the wide song list, and the log."""
    from PIL import Image
    folder = HERE / name
    for frame in (4800, 14400):                                  # on a busy computer the song list is ready later
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
        for file, place in ((PC, "gc471_pc.exe"), (BUILD.parent / "soft9/Release/d3d9.dll", "d3d9.dll"), (card / "arcade.sav", "arcade.sav")):
            shutil.copyfile(file, folder / place)
        (folder / "pc.ini").write_text(f"list.place=0 {SONG} 1\nlist.open=1\n")
        env = game_data() | {k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")} | {"GC_SWITCH_DIR": str(pack)}
        sets_ = ["picture.wide=1", "wide.width=960", "wide.height=540", "wide.always=1", "hd.tell=1", "hd.now=1", f"test.from={frame - 1}", *sets]
        subprocess.run([str(folder / "gc471_pc.exe"), "--fast", "--quick", "--auto", "--profile", str(folder), "--frames", str(frame + 2), "--shots", str(frame),
                        str(folder), "--list", "." * 400, *[x for s in sets_ for x in ("--set", s)]], env=env, cwd=folder, timeout=600)
        shot, log = folder / f"{frame:06d}-wide.bmp", (folder / "arcade.log").read_text(errors="replace")
        if shot.exists() and "CSelectMusicTask" in log:
            break
    with Image.open(io.BytesIO(shot.read_bytes())) as image:
        return image.convert("RGB").getpixel((591, 145)), log


def covers(small, card, expect):
    """The covers in full size, see part 6."""
    def with_cover(name, color, **more):
        """A copy of the small folder that brings a cover."""
        return cover_in(shutil.copytree(small, HERE / f"cover-{name}", copy_function=os.link), color, **more)
    green, other = with_cover("own", (0, 200, 0)), with_cover("other", (0, 200, 0), mark="512x256-00000000")
    torn = with_cover("torn", (0, 200, 0))
    (torn / "HD/jackets/index.tsv").write_text("gc-hd\t1\tjackets\nnonsense\n")
    better = cover_in(HERE / "better", (0, 0, 200)) / "HD"
    looks = {"none": (small, "hd.mode=0"), "original": (green, "hd.mode=0"), "enhanced": (green, "hd.mode=1"), "pack": (green, "hd.mode=1", f"hd.folder={better}"),
             "pack-off": (green, "hd.mode=0", f"hd.folder={better}"), "other": (other, "hd.mode=1"), "torn": (torn, "hd.mode=1")}
    with concurrent.futures.ThreadPoolExecutor(min(len(looks), max(2, (os.cpu_count() or 4) // 3))) as pool:
        seen = dict(zip(looks, pool.map(lambda k: cover_seen(f"look-{k}", looks[k][0], card, *looks[k][1:]), looks)))
    is_, plain = {k: v[0] for k, v in seen.items()}, seen["none"][0]
    expect(plain not in ((0, 200, 0), (0, 0, 200)) and is_ == dict(none=plain, original=(0, 200, 0), enhanced=(0, 200, 0), pack=(0, 0, 200), torn=plain, other=plain) | {"pack-off": (0, 200, 0)},
           f"covers in full size are used, a pack may have better ones: {is_}")
    expect("cannot be used" in seen["torn"][1] and all("cannot be used" not in seen[k][1] for k in looks if k != "torn"), "a damaged index is left out, and the log says so")


def every_chart(pack, jobs):
    """Loads and begins every chart of the folder. Returns what went wrong and the number of the song of each chart.
    test_tour.py does the same with the game's own."""
    def part(i):
        """One part of them."""
        folder = HERE / f"tour{i}"
        folder.mkdir()
        done = subprocess.run([str(PC), "--headless", "--fast", "--profile", str(folder), "--tour", str(i), str(jobs * 2), "45", "--set", "tour.from=1000"],
                              cwd=folder,
                              env=game_data() | {"GC_SWITCH_DIR": str(pack), "LOCALAPPDATA": str(folder)})
        return done.returncode, (folder / "arcade.log").read_text(errors="replace")
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        runs = list(pool.map(part, range(jobs * 2)))
    faults = [line.strip() for code, log in runs for line in log.splitlines() if re.search(r"Failed|Stopped|Crash|Cannot|Missing data/(stage/2d/ww_|stage/ww_|stage/sound|model/\w)", line)]
    faults += [f"exit code {code}" for code, _ in runs if code]
    charts = [c for _, log in runs for c in re.findall(r"Tour: song (\d+) difficulty (\d), (\d+) notes", log)]
    faults += [f"song {s} difficulty {d} has no notes" for s, d, n in charts if n == "0"]
    planned = {int(n) for _, log in runs for n in re.findall(r"Tour: \d+ of (\d+) charts", log)}
    if planned != {len(charts)}:
        faults.append(f"{len(charts)} of {planned} charts played")
    return faults, [int(s) for s, *_ in charts]


def main():
    """Runs all parts. Returns 1 when something is wrong."""
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--pack", type=pathlib.Path)
    p.add_argument("--jobs", type=int, default=8)
    p.add_argument("--covers", action="store_true", help="only part 6")
    a = p.parse_args()
    clock, faults = time.time(), []
    shutil.rmtree(HERE, ignore_errors=True)
    HERE.mkdir(parents=True)

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        if not true:
            faults.append(what)

    def clean(run):
        """Whether a run ended as it should."""
        return run[1] == 0 and run[2].rstrip().endswith("Ended") and "Failed" not in run[2] and "Crash" not in run[2]

    small = small_pack(HERE / "small")
    base = play("base")
    if a.covers:
        covers(small, base[0], expect)
        print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
        return int(bool(faults))
    count = songs_in(base[2])
    expect(clean(base) and count in (873, 898) and "Switch" not in base[2] and not (base[0] / "switch.sav").exists(),
           f"without the folder: {count} songs, no trace of it")
    length = (base[0] / "arcade.sav").stat().st_size

    # With the folder: the list opens at the new song.
    ini = f"list.place=0 {SONG} 1\nlist.open=1\n"
    first = play("first", small, base[0], ("--free", "1", "--quick"), ini=ini)
    expect(clean(first) and songs_in(first[2]) == count + 1 and "1 songs, 1 avatars, 1 navigators" in first[2], f"with it: {count + 1} songs")
    got = choices(first[0])
    expect(got["songs"] == {SONG} and got["last"] == SONG, f"the new song was played and is in switch.sav: {got}")
    expect((first[0] / "arcade.sav").stat().st_size == length, "the card is as long as without the folder")
    choose(first[0], AVATAR, NAVIGATOR)
    second = play("second", small, first[0], ("--free", "1", "--quick"), ini=ini)
    got = choices(second[0])
    expect(clean(second) and got["chosen"] == (AVATAR, NAVIGATOR) and got["without"][0] < 1000 and got["without"][1] < 1000,
           f"new avatar and navigator, and the card keeps the ones before: {got}")
    expect("Missing data/model/ww_" not in second[2] and f"Missing data/2d_boost/navigator/{NAVIGATOR + 1}" not in second[2], "their files are found")

    # The same card without the folder, and with it again.
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        jobs = [pool.submit(play, "gone", None, second[0]), pool.submit(play, "arcade", None, second[0], ("--auto",), ARCADE, 42000),
                pool.submit(play, "moved", HERE / "no such folder", second[0])]
        gone, arcade, moved = (j.result() for j in jobs)
    kept = (second[0] / "switch.sav").read_bytes()
    for name, run in (("without the folder", gone), ("in the arcade program", arcade), ("with a folder that is gone", moved)):
        expect(clean(run) and "cannot be read" not in run[2] and songs_in(run[2]) == count and "The first visit" not in run[2],
               f"the card goes on {name}: {songs_in(run[2])} songs, exit {run[1]}")
        expect((run[0] / "switch.sav").read_bytes() == kept and (run[0] / "arcade.sav").stat().st_size == length, f"{name}: switch.sav is untouched")
    back = play("back", small, gone[0], ("--free", "0"), frames=9000)
    expect(clean(back) and choices(back[0])["songs"] == {SONG} and choices(back[0])["chosen"][0] == AVATAR, "with the folder again: score and avatar are back")

    # Damaged folders.
    def broken(name, change):
        """A copy of the small folder with a fault, and a run with it."""
        folder = HERE / f"broken-{name}"
        shutil.copytree(small, folder, copy_function=os.link)
        change(folder)
        return name, play(f"with-{name}", folder, second[0], ("--free", "0"), frames=9000)

    def rewrite(file, change):
        """Changes a file of a copy, without touching the one that it is a link to."""
        def do(folder):
            """The change."""
            data = change((folder / file).read_bytes())
            (folder / file).unlink()
            (folder / file).write_bytes(data)
        return do
    kinds = {"no-ini": lambda f: (f / "pack.ini").unlink(), "format": rewrite("pack.ini", lambda d: b"format=2\n"),
             "no-list": lambda f: (f / "boot/player.dat").unlink(), "short": rewrite("boot/stage_param.dat", lambda d: d[:-9]),
             "long": rewrite("boot/navigator.dat", lambda d: d + b"x"), "count": rewrite("boot/player.dat", lambda d: b"\x7f\xff" + d[2:]),
             "ids": rewrite("boot/stage_param.dat", lambda d: d[:2] + b"\0\0\0\7" + d[6:]), "faces": rewrite("faces.txt", lambda d: b"1002 x")}
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for name, run in pool.map(lambda k: broken(*k), kinds.items()):
            why = re.search(r"left out: (.*)", run[2])
            expect(clean(run) and songs_in(run[2]) == count and why and (run[0] / "switch.sav").read_bytes() == kept,
                   f"a folder with a fault ({name}) is left out: {why[1] if why else run[2][-200:]}")

    # A damaged file beside the card, and a new card.
    torn = HERE / "torn"
    torn.mkdir()
    shutil.copyfile(second[0] / "arcade.sav", torn / "arcade.sav")
    (torn / "switch.sav").write_bytes(kept[:-20])
    run = play("after-torn", small, torn, ("--free", "0"), frames=9000)
    expect(clean(run) and (run[0] / "switch.sav.unreadable").read_bytes() == kept[:-20] and choices(run[0])["songs"] == set(),
           "a damaged switch.sav is set aside, and the card goes on")
    run = play("new-card", small, second[0], keep=("switch.sav",))
    expect(clean(run) and (run[0] / "switch.sav.old").exists() and SONG not in choices(run[0])["songs"], "a new card does not get the old scores")

    # A play with the new avatar, of a song of the game and of a new one, as a friend without the folder gets it.
    for name, song, seen in (("known", 65, True), ("unknown", SONG, False)):
        made = play(f"made-{name}", small, second[0], ("--free", "1", "--quick"),
                    ini=f"list.place=0 {song} 1\nlist.open=1\nlink.record=1\nlink.keep=1\n")
        files = [f for f in (made[0] / "plays").glob("*") if f.is_file()]
        run = play(f"watched-{name}", args=("--watch", str(files[0]))) if files else (made[0], "no play", made[2])
        said = re.search(rf"[Ss]ong {song}, difficulty \d.*", run[2])
        expect(files and "Crash" not in run[2] and run[2].rstrip().endswith("Ended") and said and ("cannot be played" not in said[0]) == seen,
               f"a friend without the folder and a play of {'a song of the game' if seen else 'a new song'}: {said[0] if said else run[1]}")

    covers(small, base[0], expect)

    if a.pack:
        found, songs = every_chart(a.pack.resolve(), a.jobs)
        expect(not found and songs and min(songs) >= 1000, f"every new chart loads and begins: {len(songs)} of {len(set(songs))} songs {found[:5]}")
    print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
