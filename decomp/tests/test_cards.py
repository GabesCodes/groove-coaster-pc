"""Several cards in the PC edition, and cards that earn their songs.

    python decomp/tests/test_cards.py               # 1 minute

Build gc471_pc and gc471_arcade first. What has to be locked is worked out here, from the game's list of songs and the bytes of the card.
The page "IC cards" of Play.exe is in test_launcher.py.
"""
import concurrent.futures
import ctypes
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from test_pc import BUILD, OUT, SCREENS, game_data  # noqa: E402
from test_courses import OWN  # noqa: E402
from test_records import CHART, catalog, fill, tables  # noqa: E402

SONG, BOUGHT = 5, 0x28                 # RecordKind in session.h, and the place of `bought` in its rows
KEY = ["--repeat", "CSelectMusicTask+30-33:9000:1024"]     # the key for the menu, once
LIST = ["--quick", "--auto", "--list", "U" * 60]


def play(job):
    """One run: its name, program, frames, arguments, and {file of the profile: content}. Returns its name, exit code, screens and log."""
    name, exe, frames, args, files = job
    folder = OUT / "pc" / name
    shutil.rmtree(folder, ignore_errors=True)
    for file, content in {"pc.ini": b"", **files}.items():
        (folder / file).parent.mkdir(parents=True, exist_ok=True)
        (folder / file).write_bytes(content.encode() if isinstance(content, str) else content)
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    try:
        code = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), "--frames", str(frames), *args], env=env, cwd=folder,
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    log = folder / "arcade.log"
    text = log.read_text(errors="replace") if log.exists() else ""
    return name, code, [b or c for _, b, c in SCREENS.findall(text)], text


def ini(path):
    """A file with settings as a dictionary. Empty without one."""
    return dict(line.split("=", 1) for line in path.read_text().splitlines() if "=" in line) if path.exists() else {}


def prices():
    """{song: SongData::price}, read here once more, because catalog() leaves it out."""
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
    data, at, out = (pathlib.Path(game_data()["GC471_GAME_DIR"]) / "data/boot/stage_param.dat").read_bytes(), 2, {}

    def text():
        """Passes over a text, which has its length in front."""
        nonlocal at
        at += 1 + data[at]
    for _ in range(struct.unpack_from(">H", data)[0]):
        number = struct.unpack_from(">I", data, at)[0]
        at += 4
        for _ in range(5):
            text()
        at += 1
        text()
        at += 4
        text()
        at += 22
        for _ in range(14):
            text()
        out[number] = struct.unpack_from(">i", data, at)[0]
        at += 6
        text()
        at += 1
    return out


def locked(card, price):
    """The songs with a price that this card has not won."""
    rows = tables(card)[SONG]
    return {s for s, p in price.items() if p < 0 and (s, 0) in rows and not struct.unpack_from("<i", card, rows[s, 0] + BOUGHT)[0]}


def rules(card, songs):
    """The highest level and the number of Extra charts that the original's rules open, see CNesysCommTask::ListSongs()."""
    rows, limit, extras = tables(card)[CHART], 10, 0
    for song, (_, levels, names) in songs.items():
        def best(d):
            """Whether the chart has rank S."""
            rank, plays = struct.unpack_from("<iI", card, rows[song, d] + 0x20)
            return plays > 0 and rank == 0
        done = [d for d in range(3) if best(d)]
        if len(done) == 3 and names[3]:
            extras += 1
            done += [3] * best(3)
        limit = max([limit, *(levels[d] + 1 for d in done)])
    return min(limit, 15), extras


def main():
    """Runs the test. Exit code 1 with a fault."""
    exe, arcade, faults = str(BUILD / "Release/gc471_pc.exe"), str(BUILD / "Release/gc471_arcade.exe"), 0
    songs, price = catalog(), prices()
    won = {s for s, p in price.items() if p < 0}

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true

    def run(*jobs):
        """Runs programs side by side. Returns {name: (screens, log)}."""
        with concurrent.futures.ThreadPoolExecutor(5) as pool:
            done = {r[0]: r for r in pool.map(play, jobs)}
        bad = [(n, r[1]) for n, r in done.items() if r[1] != 0 or not r[3].rstrip().endswith("Ended")]
        expect(not bad, f"{len(done)} runs end cleanly {bad or ''}")
        return {n: r[2:] for n, r in done.items()}

    def file(name, path="arcade.sav"):
        """A file that a run has left."""
        return (OUT / "pc" / name / path).read_bytes()

    def page(log):
        """What the page with the locked songs says each time: keys, locked songs, highest level, Extra charts."""
        return [tuple(map(int, found)) for found in re.findall(r"Keys: (\d+) keys, (\d+) songs are locked, levels up to (\d+), (\d+) Extra", log)]

    expect(len(won) == 49 and not any(p > 0 for p in price.values()), f"the original's list has {len(won)} songs that have to be won")

    # ---- Several cards. A new one in a folder of its own, beside one that is there.
    run(("cards-first", exe, 30000, ["--free", "1"], {}))
    first = file("cards-first")
    other = {"arcade.sav": first, "pc.ini": "card.use=2\nmissions.day=1\nmissions.trophies=7\nlist.place=0 65 0\n"}
    done = run(("cards-new", exe, 30000, ["--free", "1"], other),
               ("cards-wrong", exe, 9000, LIST, {"arcade.sav": first, "pc.ini": "card.use=-4\n"}),
               ("cards-typo", exe, 9000, LIST, {"arcade.sav": first, "pc.ini": "card.use=2x\n"}))
    folder = OUT / "pc/cards-new"
    expect("first visit" in done["cards-new"][1] and "CResultTask" in done["cards-new"][0], "an empty place gives a new card, which plays a song")
    expect(file("cards-new") == first and not (folder / "card-copies").exists(), "the first card is the same in every byte")
    own, shared = ini(folder / "cards/2/card.ini"), ini(folder / "pc.ini")
    expect(own.get("missions.trophies") != "7" and own.get("missions.day", "1") != "1" and "list.place" in own, f"the new card has missions and a place of its own: {own}")
    expect((shared["missions.day"], shared["missions.trophies"], shared["list.place"]) == ("1", "7", "0 65 0"), "those of the first card stay as they were")
    expect(all("first visit" not in done[n][1] and not (OUT / "pc" / n / "cards").exists() for n in ("cards-wrong", "cards-typo")), "a wrong number is the first card")
    second = file("cards-new", "cards/2/arcade.sav")
    done = run(("cards-again", exe, 9000, LIST, {"arcade.sav": first, "cards/2/arcade.sav": second, "pc.ini": "card.use=2\n"}),
               ("cards-back", exe, 9000, LIST, {"arcade.sav": first, "cards/2/arcade.sav": second, "pc.ini": "card.use=0\n"}),
               ("cards-damaged", exe, 9000, LIST, {"arcade.sav": first, "cards/2/arcade.sav": second[:5000],
                                                    "cards/2/card-copies/arcade-2026-12-31-120000.sav": second, "pc.ini": "card.use=2\n"}))
    expect(all("first visit" not in log for _, log in done.values()), "both cards are found again")
    expect(list((OUT / "pc/cards-again/cards/2/card-copies").glob("*.sav")) and not (OUT / "pc/cards-again/card-copies").exists(), "copies are kept beside their card")
    expect(file("cards-back", "cards/2/arcade.sav") == second, "the second card is left alone while the first is in use")
    expect("takes its place" in done["cards-damaged"][1] and len(file("cards-damaged", "cards/2/arcade.sav")) == len(second), "a damaged card gets its own copy back")

    # ---- Songs that have to be earned.
    full = fill(first, songs)
    walk = [*KEY, "--panel", "DDB"]
    done = run(("cards-open", exe, 9000, [*LIST, *KEY, "--panel", "DDBMM"], {"arcade.sav": full}),
               ("cards-earn", exe, 9000, [*LIST, *walk], {"arcade.sav": first, "card.ini": "card.earn=1\n"}),
               ("cards-earn-full", exe, 9000, [*LIST, *walk], {"arcade.sav": full, "card.ini": "card.earn=1\n"}),
               ("cards-earn-some", exe, 9000, [*LIST, *walk], {"arcade.sav": full, "card.ini": "card.earn=1\ncard.keys=4\ncard.open=11 149 x\n"}),
               ("cards-guest", exe, 9000, ["--auto-guest"], {"card.ini": "card.earn=1\n"}))
    expect(not locked(file("cards-open"), price) and not page(done["cards-open"][1]), "a usual card has every song, and no page with locked ones")
    expect(page(done["cards-earn"][1]) == [(0, 49, *rules(first, songs))],
           f"a card that earns them: {page(done['cards-earn'][1])}")
    expect(page(done["cards-earn-full"][1]) == [(0, 49, *rules(full, songs))], f"levels and Extra charts by rank S: {page(done['cards-earn-full'][1])}")
    expect([p[:2] for p in page(done["cards-earn-some"][1])] == [(4, 47)], "two songs are open already")

    # ---- Three songs give a key. It opens a song, which is played at once.
    done = run(("cards-key", exe, 40000, ["--free", "3"], {"arcade.sav": first, "card.ini": "card.earn=1\n"}),
               ("cards-spend", exe, 30000, ["--quick", "--free", "1", "--list", "U" * 60, *KEY, "--panel", "DDBDBBB"],
                {"arcade.sav": first, "card.ini": "card.earn=1\ncard.keys=1\n"}),
               ("cards-search", exe, 9000, [*LIST, *KEY, "--panel", "DDB" "cosmic" "BBB"], {"arcade.sav": first, "card.ini": "card.earn=1\ncard.keys=2\n"}),
               ("cards-on", exe, 9000, [*LIST, *KEY, "--panel", "DDB" "DBB" "M" "BB" "MMM"], {"arcade.sav": first, "card.ini": "card.earn=1\ncard.keys=3\n"}),
               ("cards-away", exe, 9000, [*LIST, *KEY, "--panel", "DDBDBBB", "--repeat", "CDifficultyTask+60-63:90000:1024"],
                {"arcade.sav": first, "card.ini": "card.earn=1\ncard.keys=1\n"}),
               ("cards-poor", exe, 9000, [*LIST, *KEY, "--panel", "DDBBMM"], {"arcade.sav": first, "card.ini": "card.earn=1\n"}),
               ("cards-keep", exe, 9000, [*LIST, *KEY, "--panel", "DDBBMMM"], {"arcade.sav": first, "card.ini": "card.earn=1\ncard.keys=1\n"}))
    kept = {n: ini(OUT / "pc" / n / "card.ini") for n in done}
    told = re.findall(r"Keys: (\d) songs for the next one, (\d+) keys", done["cards-key"][1])
    expect(told[:3] == [("1", "0"), ("2", "0"), ("0", "1")] and kept["cards-key"]["card.keys"] == "1", f"three finished songs give a key: {told}")
    expect(locked(file("cards-key"), price) == won, "and the card says that 49 songs are locked")
    expect(len(set(kept["cards-on"]["card.open"].split())) == 2 and kept["cards-on"]["card.keys"] == "1", f"two songs one after the other: {kept['cards-on']}")
    opened = [int(n) for n in kept["cards-spend"].get("card.open", "").split()]
    card = file("cards-spend")
    expect(len(opened) == 1 and kept["cards-spend"]["card.keys"] == "0" and locked(card, price) == won - set(opened), f"the key opens song {opened}")
    rows, old = tables(card)[CHART], tables(first)[CHART]
    played = {s for (s, d), at in rows.items() if card[at + 0x24:at + 0x28] != first[old[s, d] + 0x24:old[s, d] + 0x28]}
    expect("is played at once" in done["cards-spend"][1] and played == set(opened), f"and it is played: {played}")
    away = [s for s in done["cards-away"][0] if s in ("CSelectMusicTask", "CDifficultyTask", "CGameMainTask")]
    expect(away[:3] == ["CSelectMusicTask", "CDifficultyTask", "CSelectMusicTask"] and "song 13 was not played" in done["cards-away"][1]
           and re.search(r"Back to the song list.*?List: tab \d+, row 13,", done["cards-away"][1], re.S), "the way back from it leads to the song in the list, where it is now")
    expect(ini(OUT / "pc/cards-search/card.ini") == {"card.earn": "1", "card.keys": "1", "card.open": "680"}
           and "song 680 is played at once" in done["cards-search"][1], "a song is found by its letters")
    expect("card.open" not in kept["cards-poor"] and "card.open" not in kept["cards-keep"] and kept["cards-keep"]["card.keys"] == "1",
           "nothing opens without a key, or when the player says no")

    # ---- Everything open, and back. The arcade program knows nothing of it and reads the card.
    earned = {"arcade.sav": card, "card.ini": f"card.earn=0\ncard.keys=3\ncard.open={opened[0] if opened else 0}\n"}
    done = run(("cards-all", exe, 15500, ["--free", "1"], earned), ("cards-arcade", arcade, 9000, ["--auto"], {"arcade.sav": card}))
    expect(not locked(file("cards-all"), price) and ini(OUT / "pc/cards-all/card.ini")["card.keys"] == "3", "everything open, and the keys are kept")
    done = run(("cards-again-earn", exe, 15500, ["--free", "1"], {"arcade.sav": file("cards-all"), "card.ini": earned["card.ini"].replace("earn=0", "earn=1")}))
    expect(locked(file("cards-again-earn"), price) == won - set(opened), "and back: what was earned is still there")
    # ---- A course above the card's level has its own charts, and not the easiest ones.
    hard = [s for s, (kind, levels, names) in sorted(songs.items()) if kind == 0 and names[2] and levels[2] in (12, 13) and price[s] >= 0 and s < 400][:2]
    done = run(("cards-course", exe, 27500, ["--quick", "--free", "2", "--list", "U" * 60, *KEY, "--panel", "D" + OWN + "BB"],
                {"arcade.sav": first, "card.ini": "card.earn=1\n", "pc.ini": "list.place=0 65 0\ncourse.own-1=" + " ".join(f"{s}:2" for s in hard) + " |Test\n"}))
    played = re.findall(r"Course: result \d, song (\d+) (\d),", done["cards-course"][1])
    expect(played == [(str(s), "2") for s in hard], f"a course with levels that the card has not earned: {played}")

    # ---- Files with settings that another program holds, that are broken, and that the launcher changes meanwhile.
    good = "card.earn=1\ncard.keys=3\ncard.open=11\n"
    done = run(("cards-broken", exe, 9000, LIST, {"arcade.sav": first, "card.ini": b"\0" * 300, "card.ini.bak": good, "pc.ini": b"\0" * 90, "pc.ini.bak": "other.future=7\n"}))
    folder = OUT / "pc/cards-broken"
    now = ini(folder / "card.ini")
    expect(now["card.keys"] == "3" and now["card.open"] == "11" and ini(folder / "pc.ini")["other.future"] == "7" and (folder / "card.ini.damaged").read_bytes() == b"\0" * 300, f"broken files come back from their copies: {now}")
    holds, name = [], "cards-held"

    def hold():
        """Opens both files as soon as they are there, so that nobody else can."""
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateFileW.restype = ctypes.c_void_p
        for file in ("card.ini", "pc.ini"):
            path, end = OUT / "pc" / name / file, time.time() + 20
            while time.time() < end:
                if path.exists() and path.stat().st_size:
                    h = k.CreateFileW(str(path), 0x80000000, 0, None, 3, 0, None)
                    if h not in (None, ctypes.c_void_p(-1).value):
                        holds.append(h)
                        break
                time.sleep(.001)
    shutil.rmtree(OUT / "pc" / name, ignore_errors=True)
    thread = threading.Thread(target=hold)
    thread.start()
    kept_ = "other.future=7\nmissions.day=1\n"
    done = run((name, exe, 9000, LIST, {"card.ini": good, "pc.ini": kept_, "arcade.sav": first}))
    thread.join()
    for h in holds:
        ctypes.WinDLL("kernel32").CloseHandle(ctypes.c_void_p(h))
    expect(len(holds) == 2 and (OUT / "pc" / name / "card.ini").read_text() == good and (OUT / "pc" / name / "pc.ini").read_text() == kept_ and "left alone" in done[name][1],
           "files that another program holds are left alone")
    folder = OUT / "pc/cards-beside"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir()
    (folder / "arcade.sav").write_bytes(first)
    (folder / "pc.ini").write_text("list.place=0 65 0\nmissions.pretend=1\n")
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    line = [exe, "--headless", "--fast", "--profile", str(folder), "--frames", "30000", "--free", "1"]
    game = subprocess.Popen(line, env=env, cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    end = time.time() + 60
    while time.time() < end and "Start CSelectGameTask" not in ((folder / "arcade.log").read_text(errors="replace") if (folder / "arcade.log").exists() else ""):
        time.sleep(.01)
    second = subprocess.run(line, env=env, cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60).returncode
    alone = game.poll() is None
    text = (folder / "pc.ini").read_text()
    (folder / "pc.ini.tmp").write_text(text + "card.use=2\nhd.mode=1\n")  # as the launcher does it
    os.replace(folder / "pc.ini.tmp", folder / "pc.ini")
    code = game.wait(120)
    now, was = ini(folder / "pc.ini"), dict(x.split("=", 1) for x in text.splitlines() if "=" in x)
    own = [k for k in now if now[k] != was.get(k) and k not in ("card.use", "hd.mode")]
    expect(second == 15 and alone and not code, f"a second game with the same card does not start: exit code {second}")
    expect(now.get("card.use") == "2" and now.get("hd.mode") == "1" and own, f"what the launcher changes while the game runs stays, and so does what the game changes: {own}")
    print("No fault" if not faults else f"{faults} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    raise SystemExit(main())
