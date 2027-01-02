"""The PC edition: songs are the arcade's, and its additions work.

    python decomp/tests/test_pc.py                  # half a minute
    python decomp/tests/test_pc.py --code           # only the comparison of the code, 20 seconds

Build gc471_arcade and gc471_pc first.

1. The code: every decompiled file outside of MENUS must compile to the same machine code in both programs, function by
   function, with the same names in the same places. So nothing in a song can differ: judge, score, chart, clock, camera,
   drawing, sound. MENUS may only grow by files that are no part of a song.
2. The control: a file that did change has to be noticed.
3. The menus: a test player plays Free Play, stops, waits, plays as a guest and plays an ordinary game after it.
4. Favorites: he marks songs, takes that back, finds them in their tab, and after a restart, also in the arcade program.
5. Pause, restart and leaving a song, the options, the song finder, the quick start.
6. The files of the profile: copies of the card, a damaged card, what a crash leaves.

What songs do in the running game is a test of its own, `test_whole.py`, then
`test_whole.py --arcade --exe build/Win32/Release/gc471_pc.exe --more "--free 99"`.
"""
import argparse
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

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data  # noqa: E402
from image import ROOT  # noqa: E402

BUILD = ROOT / "build/Win32"
# Decompiled files that the PC edition may change. None of them runs during a song.
MENUS = {"start", "custom", "trophy", "selectgame", "selectmusic", "difficulty", "result", "reward", "credit"}
# Files of port/ with additions: menu movies, test players, command line.
PORT = {"anim_movie", "movies", "autoplay", "main"}
# Files of port/ that run during a song and may only get new functions. What was there has to stay the same.
ADDED = {"controls"}
# Files in which only these functions may differ. The window: who makes the device, and who shows the finished picture.
# The card reader has the card at once. Previews are opened beforehand, and nothing else plays music from the disk.
# The optional folder with the Switch songs and custom songs: a file that the game does not have is looked for there or made from them, their rows
# are added to the lists, and the card is split when it is stored. gameFileExists() and RequestCardSelect() contain hasFile() and countTrophies().
# neverPlayed() leaves custom songs out, when a card is read. That a song of the game loads and plays the same is up to test_whole.py
ONLY = {"screen": ("openScreen", "endFrame"), "saves": ("CardReader", "cardPutAway", "OpenSongs", "OpenExtras", "?store@", "?read@", "?newCard@", "?countTrophies@", "?neverPlayed@", "?RequestCardSelect@"),
        "files": ("OpenStreamFile", "?locate@", "?hasFile@", "?gameFileExists@", "?readFile@", "?LoadFile@")}
# The recorded player of the tests. Only runs with `--replay`.
TESTS = {"replay"}


def functions(path):
    """What an object file defines: name of each function or variable -> fingerprint of its bytes and of the names that
    they refer to. Debug information is left out."""
    data = path.read_bytes()
    machine, sections = struct.unpack_from("<HH", data)
    big = (machine, sections) == (0, 0xFFFF)                       # /bigobj
    if big:
        sections, table, count = struct.unpack_from("<III", data, 44)
        start, size, form = 56, 20, "<8sIihBB"
    else:
        table, count = struct.unpack_from("<II", data, 8)
        start, size, form = 20 + struct.unpack_from("<H", data, 16)[0], 18, "<8sIhhBB"
    strings = table + size * count

    def text(raw):
        """A name of the symbol table."""
        if raw[:4] != b"\0\0\0\0":
            return raw.rstrip(b"\0").decode()
        at = strings + struct.unpack("<I", raw[4:])[0]
        return data[at:data.index(b"\0", at)].decode()

    symbols, i = {}, 0
    while i < count:
        raw, value, section, _, kind, extra = struct.unpack_from(form, data, table + size * i)
        symbols[i] = (text(raw), value, section, kind)
        i += 1 + extra
    # Names of the compiler with a number that only counts, such as $LN12 or __unwindfunclet$...$0
    plain = {i: re.sub(r"^\$(\w*?)\d+(@.*)?$", r"$\1", s[0]) for i, s in symbols.items()}
    # A hash of the file's path is in the names of what belongs to the file alone.
    plain = {i: re.sub(r"\?A0x[0-9a-f]{8}", "?A0x", n) for i, n in plain.items()}
    inside = {}
    for i, s in symbols.items():
        if s[3] in (2, 3) and not s[0].startswith("."):
            inside.setdefault(s[2], []).append((s[1], plain[i]))
    out = {}
    for n in range(sections):
        name, _, _, length, raw, relocations, _, many, _, flags = struct.unpack_from("<8sIIIIIIHHI", data, start + 40 * n)
        if name.startswith((b".debug", b".drectve", b".chks")) or not length:
            continue
        body = b"" if flags & 0x80 else data[raw:raw + length]
        refers = []
        for k in range(many):
            at, symbol, kind = struct.unpack_from("<IIH", data, relocations + 10 * k)
            refers.append((at, plain[symbol], symbols[symbol][1] if symbols[symbol][3] == 3 else 0, kind))
        what = sorted(inside.get(n + 1, []))
        key = "|".join(w[1] for w in what[:3]) or f"{name.decode(errors='replace')} {len(out)}"
        print_of = hashlib.sha256(repr((length, body, refers, what)).encode()).hexdigest()
        out.setdefault(key, []).append(print_of)
    return {k: sorted(v) for k, v in out.items()}


def compare_code():
    """Compares the two programs file by file. Returns the faults, and a line about it."""
    arcade, pc = BUILD / "gc471_arcade.dir/Release", BUILD / "gc471_pc.dir/Release"
    names = sorted(p.stem for p in arcade.glob("*.obj"))
    own = sorted(p.stem for p in (ROOT / "port/pc").glob("*.cpp"))
    faults, count, changed = [], 0, set()
    if not names:
        return ["Build gc471_arcade first"], ""
    if sorted(p.stem for p in pc.glob("*.obj")) != sorted(names + own):
        faults.append("The programs consist of other files than expected")
    with concurrent.futures.ProcessPoolExecutor(8) as pool:
        read = list(pool.map(functions, [folder / f"{name}.obj" for name in names for folder in (arcade, pc)]))
    for name, old, new in zip(names, read[::2], read[1::2]):
        differ = [k for k in old.keys() | new.keys() if old.get(k) != new.get(k)]
        if name in ADDED:
            differ = [k for k in differ if k in old and not k.startswith(".sxdata")]     # numbers of the exception handlers
        if name in ONLY:                                           # texts and exception tables have no names of their own
            differ = [k for k in differ if not any(f in k for f in ONLY[name]) and not k.startswith((".", "??_C@", "__"))]
        count += len(old)
        if differ:
            changed.add(name)
            if name not in MENUS | PORT | TESTS:
                faults.append(f"{name}.cpp is part of the songs but differs: {', '.join(sorted(differ)[:3])[:200]}")
    for name in MENUS - changed:
        faults.append(f"The control: nothing was noticed in {name}.cpp, which is changed")
    source = {p.stem for p in (ROOT / "decomp/src").glob("*.*") if "PC_EDITION" in p.read_text(encoding="utf-8", errors="replace")}
    if source - MENUS:
        faults.append(f"PC_EDITION in files of the songs: {sorted(source - MENUS)}")
    return faults, f"{len(names)} files with {count} functions and variables compared, {len(names) - len(changed)} files are the same, " \
                   f"changed: {', '.join(sorted(changed))}"


SCREENS = re.compile(r"^\s*(\d+) (?:Start (C\w+Task)|(Free Play .*))$", re.M)


def play(job):
    """One run of a program. Returns its name, exit code, the screens in order with their frames, and the whole log.
    A sixth entry of the job is the content of pc.ini."""
    name, exe, frames, args, card, *settings = job
    folder = OUT / "pc" / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    if card:
        shutil.copyfile(card, folder / "arcade.sav")
    if settings:
        (folder / "pc.ini").write_text(settings[0])
    env = dict(game_data(), **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    with (folder / "out.txt").open("w") as out:
        try:
            code = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), "--frames", str(frames), *args],
                                  env=env, cwd=folder, stdout=out, stderr=out, timeout=300).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
    log = folder / "arcade.log"
    text = log.read_text(errors="replace") if log.exists() else ""
    return name, code, [(int(a), b or c) for a, b, c in SCREENS.findall(text)], text


def menus(exe, arcade):
    """Plays Free Play in several ways. Returns the faults, and prints a line for each run."""
    # The first run makes a card with a name, which the others use.
    first = play(("one", exe, 30000, ["--free", "1"], None))
    card = OUT / "pc/card.sav"
    shutil.copyfile(OUT / "pc/one/arcade.sav", card)
    jobs = [("seven", exe, 90000, ["--free", "7"], card),          # more songs than the reward screen has panels
            ("none", exe, 7000, ["--free", "0"], card),            # stops at once
            ("guest", exe, 30000, ["--free", "1", "--auto-guest"], None),
            ("idle", exe, 14000, ["--free", "0", "--idle", "7000"], card),   # longer than the 90 seconds of the song list
            ("solo", exe, 42000, ["--auto"], card, "list.open=0"),   # else it chooses other songs
            ("arcade", arcade, 42000, ["--auto"], card),
            ("refused", arcade, 100, ["--free", "1"], None)]
    with concurrent.futures.ThreadPoolExecutor(7) as pool:
        runs = {r[0]: r for r in [first, *pool.map(play, jobs)]}
    faults = []

    def expect(name, true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {name}: {what}")
        if not true:
            faults.append(f"{name}: {what}")

    for name, (_, code, _, text) in runs.items():
        if name != "refused":
            expect(name, code == 0 and text.rstrip().endswith("Ended") and "Failed" not in text and "stays as it is" not in text,
                   f"ends cleanly, exit {code}")

    def game(name):
        """The screens of the first game of a run, from the kind of game to the end."""
        names = [s for _, s in runs[name][2]]
        at = names.index("CSelectGameTask") if "CSelectGameTask" in names else len(names)
        end = names.index("CGameOverTask", at) + 1 if "CGameOverTask" in names[at:] else len(names)
        return [n for n in names[at:end] if n not in ("CUnlockRewardTask", "CVersionUpTask")]

    song = ["CSelectMusicTask", "CDifficultyTask", "CGameMainTask", "CResultTask"]
    for name, songs, rewards in (("one", 1, True), ("seven", 7, True), ("none", 0, False), ("guest", 1, False), ("idle", 0, False)):
        want = ["CSelectGameTask", "Free Play begins"] + song * songs + ["CSelectMusicTask", f"Free Play ends after {songs} songs"] + (
            ["CRewardTask"] if rewards else []) + ["CGameOverTask"]
        expect(name, game(name) == want, f"{songs} songs, then {'rewards and ' if rewards else ''}game over")
    times = {s: f for f, s in reversed(runs["idle"][2])}           # of the first game
    waited = times.get("Free Play ends after 0 songs", 0) - times.get("Free Play begins", 0)
    expect("idle", waited > 7000, f"no time limit: {waited} frames in the song list, the arcade allows 5,454")
    want = ["CSelectGameTask"] + song * 3 + ["CRewardTask", "CGameOverTask"]
    expect("solo", game("solo") == want, "an ordinary game still has three songs")

    def lengths(name):
        """How many frames each screen lasts until the next begins. Without startup and song list: they wait for threads
        that load files, and there the arcade program itself differs by a few frames from run to run. Without the
        customize screen, where the PC edition leaves out the page about the cabinet's headphones."""
        list_of = runs[name][2]
        list_of = list_of[[s for _, s in list_of].index("CNoticeTask"):]
        return [(s, after - f) for (f, s), (after, _) in zip(list_of, list_of[1:]) if s not in ("CSelectMusicTask", "CCustomTask")]

    expect("solo", lengths("solo") == lengths("arcade") and len(lengths("solo")) > 20,
           f"{len(lengths('solo'))} screens and songs last exactly as long as in the arcade program")
    expect("refused", runs["refused"][1] == 1, "the arcade program knows no Free Play")
    # A song's record is on the card before the game is over.
    expect("one", (OUT / "pc/one/arcade.sav").read_bytes() != (OUT / "pc/none/arcade.sav").read_bytes(), "the card has changed")
    return faults


def orders(exe, name, letters, card, more=()):
    """A run in which the test player follows orders in the song list, see pc::setListOrders(). Returns what the list
    showed before each order as (tab, row, favorite, rows of favorites), the marks he changed, and whether it was clean."""
    _, code, _, text = play((name, exe, 9000, ["--free", "0", "--list", letters, *more], card, "list.open=0"))
    shown = [(int(a), int(b), c == "favorite", int(d)) for a, b, c, d in
             re.findall(r"List: tab (\d+), row (\d+), (favorite|no favorite), (\d+) rows", text)]
    marks = [(int(a), b == "added") for a, b in re.findall(r"Favorite: song (\d+) (added|removed)", text)]
    clean = code == 0 and len(shown) == len(letters) and "Failed" not in text and "stays as it is" not in text
    return shown, marks, clean


def favorites(exe, arcade):
    """Marks songs in the list. Returns the faults, and prints a line for each part."""
    faults, card = [], OUT / "pc/card.sav"
    genre, level, title, score, marked, random_tab, folder = 0, 1, 2, 6, 7, 5, 50000

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} favorites: {what}")
        if not true:
            faults.append(what)

    # Opens a folder, marks two songs, takes the second back and marks it again, goes to the tab, takes it back there,
    # leaves the tab and comes back.
    shown, marks, clean = orders(exe, "mark", "TBDTDTTTRRRRTRLBDD", card)
    a, b = shown[3][1], shown[5][1]
    expect(clean and a != b and max(a, b) < folder, f"two songs, {a} and {b}")
    expect(marks == [(a, True), (b, True), (b, False), (b, True), (b, False)], "a mark for each sign on a song, none on a folder")
    expect([s[3] for s in shown[:8]] == [0, 0, 0, 0, 2, 2, 3, 2], "the tab appears with the first one and follows each change")
    expect([s[0] for s in shown[8:13]] == [genre, level, score, title, marked], "short pushes change the tab, one each")
    expect(shown[12] == (marked, b, True, 3) and shown[13] == (marked, b, False, 3), "the tab keeps its rows while it is open")
    expect(shown[14][0] == random_tab and shown[15][0] == marked and shown[15][3] == 2, "and lets go of them afterwards")
    expect((marked, a, True, 2) in shown[16:], "the other one is still there")
    # The next start: it is on the card. Taking it back in the only place where it is shown closes the tab.
    saved = OUT / "pc/favorites.sav"
    shutil.copyfile(OUT / "pc/mark/arcade.sav", saved)
    shown, marks, clean = orders(exe, "again", "RRRRBDTRLL", saved)
    expect(clean and shown[0][3] == 2 and shown[4][0] == marked and shown[6] == (marked, a, True, 2), "it is there after a new start")
    expect(marks == [(a, False)] and shown[8][0] == random_tab and shown[8][3] == 0 and shown[9][0] == title,
           "without favorites the tab is gone")
    shown, marks, clean = orders(exe, "gone", "BD", OUT / "pc/again/arcade.sav")
    expect(clean and all(s[3] == 0 and not s[2] for s in shown), "and stays so after the next start")
    # A guest has no card to keep them. Both sticks must not move the tab either.
    shown, marks, clean = orders(exe, "guest-marks", "BDTTD", None, ["--auto-guest"])
    expect(clean and not marks and {s[0] for s in shown} == {genre}, "a guest cannot mark songs")
    _, code, screens, text = play(("arcade-card", arcade, 24000, ["--auto"], saved))
    expect(code == 0 and any(s == "CResultTask" for _, s in screens) and "unreadable" not in text and "set aside" not in text,
           "the arcade program plays with the same card")
    return faults


def panels(exe):
    """Pause, restart, leaving a song, options, the song finder and the quick start. Returns the faults."""
    faults, card = [], OUT / "pc/card.sav"
    menu = ["--repeat", "CSelectMusicTask+30-33:100:1024"]         # the key for the menu
    item = ["--repeat", "CDifficultyTask+60-63:900:8", "--repeat", "CDifficultyTask+90-93:900:2"]
    many = "U" * 60
    wait = ["--repeat", "-CSelectGameTask:60:16"]                  # presses until this screen is there, then nothing
    jobs = [("leave", exe, 30000, ["--free", "1", "--leave", "500", *item], card),
            ("restart", exe, 30000, ["--free", "1", "--restart", "500"], card),
            ("finder", exe, 6000, ["--quick", "--auto", "--list", "UUUUUUUUUUUU", *menu, "--panel", "DBmasakiDB"], card),
            ("options", exe, 6000, ["--quick", "--auto", "--list", many, *menu, "--panel", "DDDDDDDB" "DLL" "DL" "DDDDB" "UUUUUUB" "DRRRR" "DRR" "MMM"], card),
            ("measure", exe, 6000, ["--quick", "--auto", "--list", many, *menu, "--panel", "DDDDDDDBBB" + "B" * 45], card),
            ("quick", exe, 6000, ["--auto", "--list", many], card, "start.quick=1"),
            ("quick-new", exe, 1500, ["--auto"], None, "start.quick=1"),
            ("last", exe, 30000, ["--free", "1"], card),
            ("patient", exe, 12000, wait, card),
            ("limits", exe, 12000, wait, card, "menu.limits=1")]
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        runs = {r[0]: r for r in pool.map(play, jobs)}

    def expect(name, true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} {name}: {what}")
        if not true:
            faults.append(f"{name}: {what}")

    def ini(name):
        """The settings that a run has left."""
        path = OUT / "pc" / name / "pc.ini"
        return dict(x.split("=", 1) for x in path.read_text().splitlines() if "=" in x) if path.exists() else {}

    for name, (_, code, _, text) in runs.items():
        expect(name, code == 0 and text.rstrip().endswith("Ended") and "Failed" not in text and "stays as it is" not in text, f"ends cleanly, exit {code}")
    text = runs["leave"][3]
    names = [s for _, s in runs["leave"][2]]
    first = names.index("CGameMainTask")
    expect("leave", re.search(r"Item \d+ is used up", text) and re.search(r"leaves song \d+ in frame 50\d, the card is as before", text),
           "the card is as before, with the item")
    expect("leave", names[first + 1] == "CSelectMusicTask" and "Free Play ends after 1 songs" in names, "back in the list, and it does not count")
    text = runs["restart"][3]
    seen = [s for _, s in runs["restart"][2]]
    expect("restart", text.count("begins again after frame") == seen.count("CGameMainTask") == seen.count("CResultTask") > 0, "one result for each song")
    found = re.search(r"Found: song (\d+), one of (\d+)", runs["finder"][3])
    after = re.findall(r"List: tab \d+, row (\d+)", runs["finder"][3][found.end():]) if found else []
    expect("finder", found and 1 < int(found[2]) < 40 and after and after[0] == found[1], f"the list goes to the song: {found and found[0]}")
    want = {"volume.music": "80", "volume.effects": "90", "start.quick": "1", "delay.sound": "20", "delay.picture": "10"}
    have = ini("options")
    # The letters switch full screen on and off again, which leaves nothing to keep but its name.
    expect("options", {k: have.get(k) for k in want} == want, f"settings are kept: {have}")
    expect("options", "Timing: judge -10 ms, music -34 ms" in runs["options"][3] and "Timing: judge 0 ms, music -24 ms" in runs["options"][3],
           "the delays reach the game, and without them it has the arcade's values")
    expect("measure", "delay.sound" not in ini("measure"), "presses without a beat change nothing")
    for name in ("quick", "quick-new"):
        expect(name, ("CSelectMusicTask" in [s for _, s in runs[name][2]]) == (name == "quick") and "The quick start ends" in runs[name][3] or
               name == "quick-new" and "The quick start" not in runs[name][3], "straight to the song list" if name == "quick" else "not without a card")
    waited = {n: "CSelectGameTask" in [s for _, s in runs[n][2]] and runs[n][2][-1][1] == "CSelectGameTask" for n in ("patient", "limits")}
    expect("patient", waited == {"patient": True, "limits": False}, "the menus wait for the player, and have the arcade's limits if he wants them")
    # The next start: the list opens with the song that was played last, in the tab where it was found.
    place = ini("last").get("list.place", "0 0 0").split()
    _, code, _, text = play(("last-again", exe, 6000, ["--quick", "--auto", "--list", "U"], card, f"list.place={' '.join(place)}"))
    row = re.search(r"List: tab (\d+), row (\d+)", text)
    expect("last", code == 0 and row and [row[1], row[2]] == place[:2] and int(place[1]) > 0, f"the list opens at song {place[1]} again")
    return faults


def files(exe):
    """Damages the card and has the program crash. Returns the faults, and prints a line for each part."""
    faults, card = [], (OUT / "pc/card.sav").read_bytes()

    def expect(true, what):
        """Notes a fault unless `true`."""
        print(f"{'ok  ' if true else 'FAIL'} files: {what}")
        if not true:
            faults.append(what)

    def start(name, content, old=(), args=()):
        """Starts the program for a moment with a card and older copies of it. Returns its folder, exit code and log."""
        folder = OUT / "pc" / name
        shutil.rmtree(folder, ignore_errors=True)
        (folder / "card-copies").mkdir(parents=True)
        (folder / "arcade.sav").write_bytes(content)
        (folder / "arcade.log").write_text("the log before")
        for when, data in old:
            (folder / "card-copies" / f"arcade-{when}.sav").write_bytes(data)
        code = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), "--frames", "50", *args], cwd=folder, timeout=120,
                              env=dict(game_data(), LOCALAPPDATA=str(folder))).returncode
        return folder, code, (folder / "arcade.log").read_text(errors="replace")

    def copies(folder):
        """Names of the copies, oldest first, without what they have in common."""
        return sorted(p.name[7:-4] for p in (folder / "card-copies").iterdir())

    folder, code, text = start("copy", card)
    kept = copies(folder)
    expect(code == 0 and len(kept) == 1 and (folder / f"card-copies/arcade-{kept[0]}.sav").read_bytes() == card, "a card is copied")
    expect((folder / "arcade-before.log").read_text() == "the log before", "the log before is kept")
    folder, code, _ = start("same", card, [("2026-01-01-000000", card)])
    expect(code == 0 and copies(folder) == ["2026-01-01-000000"], "one that did not change is not copied again")
    other = card[:100] + bytes([card[100] ^ 1]) + card[101:]
    many = [(f"2026-01-{d:02}-{h:02}0000", other) for d in range(1, 21) for h in (8, 20)]
    folder, code, _ = start("many", card, many)
    left = copies(folder)
    # The new one, then the newest ten in all, and the last one of each of 14 days.
    want = sorted({m[0] for m in many[-9:]} | {f"2026-01-{d:02}-200000" for d in range(8, 21)})
    expect(code == 0 and left[:-1] == want, f"old copies go: {len(left)} of {len(many) + 1} are left")
    folder, code, text = start("damaged", card[:5000], [("2026-01-01-000000", other), ("2026-01-02-000000", card), ("2026-01-03-000000", b"x" * 99)])
    expect(code == 0 and (folder / "arcade.sav").read_bytes() == card and (folder / "arcade.sav.damaged").read_bytes() == card[:5000],
           "the newest good copy takes the place of a damaged card, which is kept")
    folder, code, text = start("crash", card, (), ["--crash", "40"])
    left = list(folder.glob("crash-*"))
    expect(code != 0 and len(left) == 1 and (left[0] / "crash.dmp").read_bytes()[:4] == b"MDMP" and
           "Stopped: exception c0000005" in (left[0] / "arcade.log").read_text(errors="replace"), "a crash leaves a dump and the log")
    return faults


def main():
    """Runs all parts. Returns 1 when one fails."""
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--code", action="store_true", help="only compare the code")
    a = p.parse_args()
    clock = time.time()
    faults, line = compare_code()
    print(line)
    if not a.code:
        programs = str(BUILD / "Release/gc471_pc.exe"), str(BUILD / "Release/gc471_arcade.exe")
        faults += menus(*programs)
        faults += favorites(*programs)
        faults += panels(programs[0])
        faults += files(programs[0])
    for f in faults:
        print("FAULT", f)
    print(f"{len(faults)} faults; {time.time() - clock:.0f}s")
    return int(bool(faults))


if __name__ == "__main__":
    os.chdir(ROOT)
    sys.exit(main())
