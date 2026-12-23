"""The arcade EXE outside the songs: menus, missing files, quitting, saving.

    python decomp/tests/test_arcade.py                                    # half a minute
    python decomp/tests/test_arcade.py --asan build/asan/Release          # quit tests with the address checker
    python decomp/tests/test_arcade.py --exe build/Decomp-M5/gc471_arcade.exe

Every run is headless and has a profile of its own in build/decomp/arcade.
The game data is only read: --missing and --damaged make the EXE treat files as
absent or broken.
"""
import argparse
import collections
import concurrent.futures
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT  # noqa: E402
from image import ROOT  # noqa: E402

# Two mismatches are known and harmless: a skipped screen is a smaller object than the one it stands for, and
# the original frees one array as a single object. Everything else ends the run.
ASAN = "new_delete_type_mismatch=0:alloc_dealloc_mismatch=0:halt_on_error=1"
HELP_TIME, CUSTOM_TIME = 15.9, 45.9    # seconds of the first two countdowns of a game, timeLeft in custom.cpp
FIRST_SONG = 17000                 # frames until the first song of a game and its result are over
LOADED = 8000                      # until that song has started
CREDIT = 42000                     # until a game of three songs is over and the logos are back, whatever songs it picked
# Places in a save: the card with its name, how many trophies the player has, and the coins.
CARD, TROPHIES, COINS = 8, 8 + 1136 + 32 + 0x14, 8 + 1136 + 0x14


class Run:
    """One run of the EXE in a new folder.
    `code` is its exit code or "timeout", `log` its log, `errors` what the checker found.
    `clean` says that it ended by itself and without any error."""

    def __init__(self, folder, exe, args, env, prepare=None, limit=90):
        """Starts the EXE and waits for its end. `prepare` gets the folder first, `limit` is in seconds."""
        folder.mkdir()
        if prepare:
            prepare(folder)
        env = dict(env, **{k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}, ASAN_OPTIONS=ASAN)
        with (folder / "out.txt").open("w") as out:
            try:
                self.code = subprocess.run([exe, "--headless", "--fast", "--profile", str(folder), *args], env=env, cwd=folder,
                                           stdout=out, stderr=out, timeout=limit).returncode
            except subprocess.TimeoutExpired:
                self.code = "timeout"
        log = folder / "arcade.log"
        self.log = log.read_text(errors="replace") if log.exists() else ""
        self.errors = re.findall(r"ERROR: AddressSanitizer: (\S+)", (folder / "out.txt").read_text(errors="replace"))
        self.clean = self.code == 0 and not self.errors and "Stopped" not in self.log and self.log.rstrip().endswith("Ended")


def owned_rows(save):
    """[[place of a row's isNew and isOwned]] for each kind of owned things in a save. saves.cpp writes the format."""
    def number(at):
        """The number of 32 bits at a place in the save, -1 behind its end."""
        return struct.unpack_from("<I", save, at)[0] if at + 4 <= len(save) else -1

    def rows(at):
        """One list at a place: how many rows, how long each is, where they begin and end.
        None when there is no list."""
        count, size = number(at), number(at + 4)
        return (count, size, at + 8, at + 8 + count * size) if 0 <= count <= 1000000 and 0 < size < 1000 else None

    def groups(at):
        """All lists of one kind, behind their number, and where they end. None when that is not what is there."""
        found, count = [], number(at)
        at += 4
        if not 0 < count <= 100000:
            return None
        for _ in range(count):
            r = rows(at)
            if not r or r[3] > len(save):
                return None
            found.append(r)
            at = r[3]
        return found, at
    for start in range(8, 20000):      # behind the card, whose length only the EXE knows
        at, last = start + 4, None
        if not 0 < number(start) < 20:
            continue
        for _ in range(number(start) + 1):
            last = groups(at)
            if not last:
                break
            at = last[1]
        if last and len(last[0]) == 6 and all(r[1] == 40 for r in last[0]):
            return [[r[2] + 40 * k + 28 for k in range(r[0])] for r in last[0]]
    raise SystemExit("the save has another format")


def empty_card(source, kinds):
    """Gives the profile a card that owns nothing of some kinds."""
    def prepare(folder):
        """Writes the changed save into the folder of a run."""
        save = bytearray(source.read_bytes())
        for kind, places in enumerate(owned_rows(save)):
            for at in places if kind in kinds else []:
                struct.pack_into("<II", save, at, 0, 0)
        (folder / "arcade.sav").write_bytes(save)
    return prepare


def with_trophies(source, count):
    """Gives the profile a card with `count` trophies."""
    def prepare(folder):
        """Writes the changed save into the folder of a run."""
        save = bytearray(source.read_bytes())
        struct.pack_into("<i", save, TROPHIES, count)
        (folder / "arcade.sav").write_bytes(save)
    return prepare


def name_in(save):
    """The player's name on the card of a save."""
    return save[CARD + 17:].split(b"\0", 1)[0].decode()


def spans(log):
    """[(screen, first frame, how many frames)] in the order they opened"""
    found, still = [], {}
    for m in re.finditer(r"(\d+) (Start|End) (\w+)", log):
        if m[2] == "Start":
            still[m[3]] = len(found)
            found.append([m[3], int(m[1]), 0])
        elif m[3] in still:
            place = found[still.pop(m[3])]
            place[2] = int(m[1]) - place[1]
    return found


def main():
    """Starts all runs side by side, then checks them one by one. Returns 1 when a check fails, else 0."""
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", default=str(ROOT / "build/Win32/Release/gc471_arcade.exe"))
    p.add_argument("--asan", help="folder with a build of the arcade EXE for the address checker")
    p.add_argument("--jobs", type=int, default=8)
    a = p.parse_args()
    clock = time.time()
    paths = json.loads((ROOT / "private/paths.json").read_text())
    full = {k: v for k, v in os.environ.items() if not k.startswith(("GC471", "GC474"))} | {k: v for k, v in paths.items() if k.startswith("GC")}
    base = {k: v for k, v in full.items() if not k.startswith("GC474")}
    exe = str(pathlib.Path(a.exe).resolve())
    here = OUT / "arcade" / pathlib.Path(exe).parent.name      # one folder per EXE, so runs can go side by side
    if here.exists():
        shutil.rmtree(here)
    here.mkdir(parents=True)
    checked = str((pathlib.Path(a.asan) / "gc471_arcade.exe").resolve()) if a.asan else exe
    faults = []

    def expect(name, good, run):
        """Prints one check and notes it when it failed."""
        print(f"{'ok  ' if good else 'FAIL'} {name}: exit {run.code} {run.errors[:1] or ''}")
        if not good:
            faults.append(name)

    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        go = lambda *x, **k: pool.submit(Run, here / x[0], *x[1:], **k)                 # noqa: E731
        # Where song select opens in this build. It builds its lists on a thread from the next frame on.
        find = Run(here / "find", exe, ["--auto", "--frames", str(LOADED)], full).log
        when = {m[2]: int(m[1]) for m in reversed(list(re.finditer(r"(\d+) (Started|(?:Start|End) \w+)", find)))}
        opened = when["Start CSelectMusicTask"]
        quits = {f: go(f"quit{f}", checked, ["--auto", "--frames", str(f)], full)
                 for f in (10, 200, *(opened + k for k in (1, 2, 3, 5, 8, 12, 20, 30, 50, 80, 150, 400)))}
        no474 = go("no474", exe, ["--auto", "--frames", str(LOADED)], base)
        whole = go("whole", exe, ["--auto", "--frames", str(FIRST_SONG)], full)
        nosound = go("nosound", exe, ["--auto", "--frames", str(LOADED), "--missing", "data/stage/sound/"], full)
        garbage = go("garbage", exe, ["--auto", "--frames", str(LOADED), "--damaged", "data/stage/sound/"], full)
        broken = go("broken", exe, ["--auto", "--frames", "2000"], full, prepare=lambda d: (d / "arcade.sav").write_text("not a save"))
        denied = go("denied", exe, ["--auto", "--frames", "3500"], full, prepare=lambda d: (d / "arcade.sav.new").mkdir())
        # Avatars, skins, goods, titles, sounds, navigators. All of them, and each alone.
        saved = here / "find/arcade.sav"
        empty = {"nothing": range(6), "no avatar": [0], "no skin": [1], "no goods": [2], "no title": [3], "no sound": [4], "no navigator": [5]}
        empty = {k: go("card-" + k.replace(" ", "-"), checked, ["--auto", "--frames", str(LOADED)], full, prepare=empty_card(saved, v))
                 for k, v in empty.items()}
        nonsense = go("nonsense", checked, ["--auto", "--frames", str(LOADED), "--damaged", "data/stage/ac_"], full)
        cuts = {k: go(f"cut{k}", checked, ["--auto", "--frames", str(LOADED), "--cut", str(k), "data/stage/ac_"], full)
                for k in (0, 1, 10, 30, 50, 70, 90, 98)}
        # The screens before and after a game. Nobody touches the machine; then a new card, a known one, one with trophies,
        # a player who enters no name, and one who plays all three songs.
        idle_loop = go("attract", checked, ["--frames", "11800"], full)
        named = go("named", checked, ["--auto", "--frames", "3000"], full, prepare=lambda d: shutil.copy(saved, d))
        trophies = go("trophies", checked, ["--auto", "--frames", "5000"], full, prepare=with_trophies(saved, 62))
        nameless = go("nameless", checked, ["--press", "300-303:16", "--press", "600-603:16", "--frames", "7500"], full)
        credit = go("credit", exe, ["--auto", "--frames", str(CREDIT)], full, limit=240)
        # 894 has no files without the 4.74 data. The tour asks for it although it is not offered.
        forced = go("forced", exe, ["--tour", "2779", "2867", "45"], base)

        # One press is one move: down every 20 frames while one screen is open. The buttons wait for the screen itself,
        # because how many frames the loading takes depends on what else the computer does.
        moves = {"CDifficultyTask": go("moves-difficulty", exe, ["--auto", "--repeat", "CDifficultyTask+0-280:20:2",
                                                                 "--frames", str(when["End CDifficultyTask"] + 1500)], full)}
        # Time runs at the original's speed: buttons only until the first screen with a countdown, which then runs out.
        push = ["--repeat", "-CCustomTask:60:16", "--frames", "6000"]
        idle = go("idle", exe, push, full)
        moves["CCustomTask"] = go("moves-custom", exe, [*push, "--repeat", "CCustomTask+1090-1390:20:2"], full)
        for f, r in quits.items():
            expect(f"quit at frame {f}" + (f" (song select +{f - opened})" if f > opened else ""), r.result().clean, r.result())
        for screen, r in moves.items():
            r = r.result()
            sounds = collections.Counter(re.findall(r"(\d+)   play : SE_MOVE", r.log.partition(f"Start {screen}")[2]))
            twice = sum(n > 1 for n in sounds.values())
            expect(f"one press is one move in {screen}: {len(sounds)} presses, {twice} moved twice", r.clean and len(sounds) > 1 and not twice, r)
        r = idle.result()
        opened_at, decided = ([int(x) for x in re.findall(pattern, r.log.partition("Start CCustomTask")[2])] for pattern in (
            r"(\d+)   play : SE_(?:WIN_OPEN|INFO)", r"(\d+)   play : SE_KETTEI"))
        beeps = [int(x) for x in re.findall(r"(\d+)   play : SE_TIME_FIX", r.log)]
        took = [(b - a) / 60 for a, b in zip(opened_at, decided)][:2]
        steps = {b - a for a, b in zip(beeps, beeps[1:]) if b - a < 90}
        expect(f"countdowns of {HELP_TIME} and {CUSTOM_TIME} s take {', '.join(f'{x:.1f}' for x in took)} s, the last seconds beep every "
               f"{sorted(steps)} frames", r.clean and len(took) == 2 and steps == {60} and
               all(want <= have < want + 1 for want, have in zip((HELP_TIME, CUSTOM_TIME), took)), r)
        r = whole.result()
        expect("the main loop calculates with 24 bits like the original's", "Calculated with 24 bits" in r.log, r)
        expect("a song with all data, nothing left out", r.clean and "898 songs can be played" in r.log and "End CResultTask" in r.log, r)
        r = no474.result()
        left = re.findall(r"Song (\d+)  ?is left out", r.log)
        expect(f"without 4.74: {len(left)} songs are not offered, the game runs", r.clean and len(left) == 25 and "894" in left and "873 songs can be played" in r.log, r)
        r = forced.result()
        expect("a missing chart ends with a message", r.code == 14 and "Failed: A file of this song is missing" in r.log, r)
        for k, r in empty.items():
            expect(f"a card with {k} reaches the first song", r.result().clean and "Start CGameMainTask" in r.result().log, r.result())
        r = nonsense.result()
        expect("a chart that is not a chart: ends with a message", r.code == 14 and not r.errors and "Failed: A file of this song is damaged" in r.log, r)
        for k, r in cuts.items():
            r = r.result()
            expect(f"a chart cut to {k}%: ends with a message", r.code == 14 and not r.errors and "Failed: A file of this song is damaged" in r.log, r)
        r = nosound.result()
        expect("no music at all: ends with a message", r.code == 14 and "Failed: No song has" in r.log, r)
        r = garbage.result()
        expect("music that is not a sound: ends with a message", r.code == 14 and "Failed: The music of this song" in r.log, r)
        r = broken.result()
        expect("a save that cannot be read is kept", r.clean and (here / "broken/arcade.sav.unreadable").read_text() == "not a save", r)
        r = denied.result()
        expect("the player is told that saving failed, once", r.clean and r.log.count("The player is told") == 1, r)
        r = idle_loop.result()
        seen = spans(r.log)
        loop = [s for s in seen if s[0] in ("CNoticeTask", "CSignatureTask", "CNewsTask", "CTitleTask", "CDemoPlayTask")]
        want = [("CNoticeTask", 185), *[("CSignatureTask", 366), ("CNewsTask", 968), ("CTitleTask", 703), ("CDemoPlayTask", 3500)] * 2]
        expect("nobody plays: notice, logos, news, title, demo, and again: " + ", ".join(f"{s[0][1:-4]} {s[2] / 60:.0f} s" for s in loop[:5]),
               r.clean and len(loop) >= len(want) and all(a[0] == b[0] and abs(a[2] - b[1]) <= 30 for a, b in zip(loop, want)), r)

        def start(log):
            """How many frames the screen that reads the card was open in a run."""
            return next(s[2] for s in spans(log) if s[0] == "CStartTask")
        first, r = saved.read_bytes(), named.result()
        again = (here / "named/arcade.sav").read_bytes()
        have = [[struct.unpack_from("<I", first, at + 4)[0] for at in kind] for kind in owned_rows(first)]
        expect(f"a new card gets the name that was entered: {name_in(first)!r}, and owns all {sum(map(len, have))} things",
               name_in(first) == "AA" and all(all(kind) for kind in have), r)
        expect(f"the next game knows the card and does not ask: {start(find)} frames, then {start(r.log)}",
               r.clean and name_in(again) == "AA" and start(find) > start(r.log) + 400, r)
        r = nameless.result()
        order = [s[0] for s in spans(r.log)]
        expect("no name is entered in time: back to the title, no card is made", r.clean and "CGameTask" not in order and
               order[order.index("CStartTask"):].count("CSignatureTask") == 1 and not (here / "nameless/arcade.sav").exists() and
               r.log.count("play : SE_TIME_FIX") == 11, r)
        r = trophies.result()
        shown = next((s for s in spans(r.log) if s[0] == "CTrophyRewardTask"), None)
        part = r.log.partition("Start CTrophyRewardTask")[2].partition("End CTrophyRewardTask")[0]
        expect(f"62 trophies: {part.count('play : SE_EXTRA_OPEN')} rewards are shown", r.clean and shown and shown[2] > 600 and
               part.count("play : SE_EXTRA_OPEN") == 6 and "CTrophyRewardTask" not in find, r)
        r = credit.result()
        order = [s[0] for s in spans(r.log)]
        last = [s for s in spans(r.log) if s[0] == "CRewardTask"]
        expect(f"after three songs the rewards are shown for {last[0][2] if last else 0} frames, then the game is over", r.clean and len(last) == 1 and
               last[0][2] > 250 and order[:order.index("CRewardTask")].count("CResultTask") == 3 and order.index("CRewardTask") < order.index("CGameOverTask") and
               "CSignatureTask" in order[order.index("CGameOverTask"):], r)
        # 00625340: a card without any record is on its first visit, 005C63A0 gives it the coins of expconfig.cfg.
        gift = int(re.search(r"NewEntryBonusGC\s*=\s*(\d+)", (pathlib.Path(paths["GC471_GAME_DIR"]) / "data/expconfig.cfg").read_text("cp932", "replace"))[1])
        coins, = struct.unpack_from("<i", (here / "credit/arcade.sav").read_bytes(), COINS)
        expect(f"a new card gets its welcome once: {gift} coins of {coins} after its first game", r.clean and r.log.count("The first visit of this card") == 1 and
               gift < coins < gift + 5000, r)
    print(f"{len(faults)} failed; {time.time() - clock:.0f}s")
    return int(bool(faults))


if __name__ == "__main__":
    raise SystemExit(main())
