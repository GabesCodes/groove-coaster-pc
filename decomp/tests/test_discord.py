"""The status on Discord, against a stand-in for Discord on this computer. The real one is never asked: the pipe has another name.

    python decomp/tests/test_discord.py            # two minutes
    python decomp/tests/test_discord.py --songs    # whole songs with it switched on, three minutes more

Build gc471_pc first, and run `test_pc.py` and `test_whole.py` once, whose card and plays are used.

1. A song in real time: menu, song with title, artist and difficulty, the time since it has begun, pause without a time, and after it a time
   that is later by just the pause. Then it is taken back.
2. Everything is in the form that Discord asks for, never more often than every four seconds, and has nothing of the player or his room.
3. Off: nobody comes to the pipe. Without a number of an application: the same.
4. Discord does not run, comes later, goes and comes back.
5. It does not know the application: the game asks once and never again.
6. An older one that does not know `status_display_type`: it gets the status without that.
7. One that never answers, one that sends nonsense, and one that hangs up in the middle: the game goes on, and ends as fast as always.
8. `--songs`: judge and score of whole songs are the arcade's in every frame while it is on.
"""
import argparse
import concurrent.futures
import ctypes
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from ctypes import wintypes

from test_link import game_data, song
from test_pc import BUILD, OUT, ROOT

EXE = os.environ.get("GC_EXE", str(BUILD / "Release/gc471_pc.exe"))
NUMBER = "123456789012345678"
HERE = OUT / "discord"
k = ctypes.WinDLL("kernel32", use_last_error=True)
k.CreateNamedPipeW.restype = wintypes.HANDLE
k.CreateNamedPipeW.argtypes = [wintypes.LPCWSTR] + [wintypes.DWORD] * 6 + [wintypes.LPVOID]
for f, a in (("ConnectNamedPipe", [wintypes.HANDLE, wintypes.LPVOID]), ("DisconnectNamedPipe", [wintypes.HANDLE]), ("CloseHandle", [wintypes.HANDLE]),
             ("PeekNamedPipe", [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD, wintypes.LPVOID, wintypes.LPVOID, wintypes.LPVOID]),
             ("ReadFile", [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD, wintypes.LPVOID, wintypes.LPVOID]),
             ("WriteFile", [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD, wintypes.LPVOID, wintypes.LPVOID])):
    getattr(k, f).argtypes = a


class Discord:
    """What Discord does at its pipe, or something worse."""

    def __init__(self, name, way="good", after=0.0):
        """Opens the pipe after some seconds. `way`: good, unknown, old, silent, nonsense, or hangs up."""
        self.name, self.way, self.heard, self.visits, self.over = name, way, [], 0, False
        self.thread = threading.Thread(target=self.run, args=(after,), daemon=True)
        self.thread.start()

    def run(self, after):
        """Waits for the game, and answers."""
        time.sleep(after)
        while not self.over:
            pipe = k.CreateNamedPipeW("\\\\.\\pipe\\" + self.name + "0", 3, 1, 1, 65536, 65536, 0, None)       # both ways, does not wait
            while not self.over and not k.ConnectNamedPipe(pipe, None) and ctypes.get_last_error() != 535:
                time.sleep(.02)
            if self.over:
                k.CloseHandle(pipe)
                return
            self.visits += 1
            self.serve(pipe)
            k.DisconnectNamedPipe(pipe)
            k.CloseHandle(pipe)

    def serve(self, pipe):
        """One visit."""
        rest, began = b"", time.time()

        def say(kind, what):
            """An answer."""
            data = what if isinstance(what, bytes) else json.dumps(what, separators=(",", ":")).encode()
            data = struct.pack("<2I", kind, len(data)) + data
            k.WriteFile(pipe, data, len(data), ctypes.byref(wintypes.DWORD()), None)
        while not self.over:
            there = wintypes.DWORD()
            if not k.PeekNamedPipe(pipe, None, 0, None, ctypes.byref(there), None):
                return
            if self.way == "hangs up" and time.time() - began > 3 and self.visits == 1:
                return
            if not there.value or self.way == "silent":
                time.sleep(.02)
                continue
            room, got = ctypes.create_string_buffer(there.value), wintypes.DWORD()
            k.ReadFile(pipe, room, there.value, ctypes.byref(got), None)
            rest += room.raw[:got.value]
            while len(rest) >= 8 and len(rest) >= 8 + struct.unpack_from("<I", rest, 4)[0]:
                kind, size = struct.unpack_from("<2I", rest)
                what, rest = json.loads(rest[8:8 + size].decode("utf-8")), rest[8 + size:]
                self.heard.append((time.time(), kind, what))
                if kind == 0:
                    if self.way == "unknown":
                        say(2, {"code": 4000, "message": "Invalid Client ID"})
                        time.sleep(.3)
                        return
                    say(1, {"cmd": "DISPATCH", "data": {"v": 1, "user": {"id": "1", "username": "somebody"}}, "evt": "READY", "nonce": None})
                    say(3, {"still": "there"})
                    if self.way == "nonsense":
                        say(1, b"\xff{{{\"evt\":")
                        say(1, b"")
                        say(77, {"evt": "ERROR ERROR"})
                        k.WriteFile(pipe, struct.pack("<2I", 1, 0xffffffff) + b"x" * 100, 108, ctypes.byref(wintypes.DWORD()), None)
                elif kind == 1:
                    wrong = self.way == "old" and "status_display_type" in what["args"].get("activity", {})
                    say(1, dict(what, evt="ERROR", data={"code": 4000, "message": "child \"activity\" fails"}) if wrong else {"cmd": what["cmd"], "data": {}, "evt": None, "nonce": what["nonce"]})

    def shown(self):
        """Every status that was sent: when, and the activity, None when it was taken back."""
        return [(t, w["args"].get("activity")) for t, kind, w in self.heard if kind == 1]

    def end(self):
        """Closes the pipe."""
        self.over = True
        self.thread.join(5)


def game(name, options, *sets, card=True, limit=240):
    """Runs the game. Returns the exit code, its log, and how long it took."""
    folder = HERE / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    if card:
        shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    env = dict(game_data(), **{n: str(folder) for n in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")})
    began = time.time()
    try:
        code = subprocess.run([EXE, "--headless", "--profile", str(folder), *map(str, options), *[x for s in sets for x in ("--set", s)]], env=env, cwd=folder, timeout=limit).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    return code, (folder / "arcade.log").read_text(errors="replace"), time.time() - began


def on(name):
    """The settings for it."""
    return "discord.status=1", f"discord.app={NUMBER}", f"discord.pipe={name}"


def well_formed(activity):
    """Whether Discord would take this."""
    if activity is None:
        return True
    texts = [activity.get("details", "xx"), activity.get("state", "xx")]
    party = activity.get("party")
    return set(activity) <= {"type", "status_display_type", "details", "state", "timestamps", "party"} and activity["type"] == 0 and all(2 <= len(t) <= 128 for t in texts) and \
        set(activity.get("timestamps", {"start": 0})) == {"start"} and (party is None or 1 <= party["size"][0] <= party["size"][1] == 4)


def whole(expect):
    """Parts 1 and 2."""
    pipe = f"gc-test-{os.getpid()}-song-"
    there = Discord(pipe)
    start, sets = song("411:2", 2400)
    # The key for the menu in frame 900, and twelve seconds later the button on "Continue".
    code, log, _ = game("song", [*start, "--repeat", "CGameMainTask+900-903:90000:1024", "--panel", "." * 90 + "B"], *sets, *on(pipe))
    there.end()
    shown = there.shown()
    expect(code == 0 and log.rstrip().endswith("Ended") and "Discord: connected" in log, f"song: ends cleanly, exit {code}, connected")
    hello = [w for _, kind, w in there.heard if kind == 0]
    expect(hello == [{"v": 1, "client_id": NUMBER}] and any(kind == 4 and w == {"still": "there"} for _, kind, w in there.heard), "it says hello once, and answers a ping")
    expect(all(well_formed(a) for _, a in shown) and all(w["cmd"] == "SET_ACTIVITY" and w["args"]["pid"] > 0 for _, kind, w in there.heard if kind == 1), f"{len(shown)} orders in the right form")
    apart = [b[0] - a[0] for a, b in zip(shown[:-1], shown[1:]) if b[1]]
    expect(not apart or min(apart) > 3.8, f"never more often than every four seconds: {min(apart or [0]):.1f} s")
    plays = [(t, a) for t, a in shown if a and "timestamps" in a]
    expect(len(plays) == 2 and all("マウストゥーマウス – 幽閉サテライト" == a["details"] and a["state"].startswith("Hard 8") for _, a in plays), f"title, artist and difficulty: {plays and plays[0][1]}")
    first = re.search(r"\n *(\d+) Start CGameMainTask", log)
    expect(first and plays and all(-1.5 < t - a["timestamps"]["start"] < 60 for t, a in plays) and plays[0][0] - plays[0][1]["timestamps"]["start"] < 6, "the song has just begun when it is told")
    paused = [(t, a) for t, a in shown if a and "Paused" in a.get("state", "")]
    if expect(len(paused) == 1 and "timestamps" not in paused[0][1] and len(plays) == 2, "a pause has no time"):
        # The pause is 90 letters of 8 frames, and three numbers of 40.
        moved, lasted = plays[1][1]["timestamps"]["start"] - plays[0][1]["timestamps"]["start"], (90 * 8 + 120) / 60
        expect(abs(moved - lasted) < 2.5, f"afterwards the song has begun later by just the pause: {moved} s of {lasted:.0f}")
    expect(shown and shown[-1][1] is None, "at the end it is taken back")
    said = json.dumps([a for _, a in shown], ensure_ascii=False)
    expect(not re.search(r"\bAA\b", said) and str(HERE).lower() not in said.lower(), "nothing of the player is in it")
    expect(NUMBER not in log and "somebody" not in log and "マウス" not in log.split("Discord", 1)[-1][:200], "and nothing of Discord's user in the log")


def others(expect):
    """Parts 3 to 7, side by side: short runs, in real time where time matters."""
    base = f"gc-test-{os.getpid()}-"
    short = ["--auto", "--frames", 1500]                               # the title and what comes after it, 25 seconds

    def run(name, way="good", sets=None, after=0.0):
        """One game and its Discord. Returns both."""
        there = Discord(base + name + "-", way, after)
        out = game(name, short, *(on(base + name + "-") if sets is None else sets(base + name + "-")))
        there.end()
        return there, out
    jobs = {"off": lambda: run("off", sets=lambda p: (f"discord.app={NUMBER}", f"discord.pipe={p}")), "no-number": lambda: run("no-number", sets=lambda p: ("discord.status=1", "discord.app=12x", f"discord.pipe={p}")),
            "late": lambda: run("late", after=8), "back": lambda: run("back", "hangs up"), "unknown": lambda: run("unknown", "unknown"), "old": lambda: run("old", "old"),
            "silent": lambda: run("silent", "silent"), "nonsense": lambda: run("nonsense", "nonsense"), "good": lambda: run("good", sets=lambda p: ("discord.status=1", f"discord.pipe={p}")),
            "nobody": lambda: (None, game("nobody", short, *on(base + "nobody-")))}
    with concurrent.futures.ThreadPoolExecutor(5) as pool:
        runs = {n: f.result() for n, f in {n: pool.submit(j) for n, j in jobs.items()}.items()}
    usual = runs["off"][1][2]
    for n, (_, (code, log, took)) in runs.items():
        expect(code == 0 and log.rstrip().endswith("Ended") and took < usual + 6, f"{n}: ends cleanly after {took:.0f} s, exit {code}")
    expect(not runs["off"][0].visits and not runs["no-number"][0].visits, "switched off, or without a number, nobody comes")
    expect(runs["late"][0].shown() and "Discord: connected" in runs["late"][1][1], "Discord is found when it comes later")
    expect(runs["back"][0].visits == 2 and runs["back"][0].shown()[-1][1] is None and "it has gone" in runs["back"][1][1], f"and when it comes back: {runs['back'][0].visits} visits")
    expect(runs["unknown"][0].visits == 1 and "4000" in runs["unknown"][1][1], "an application that it does not know is only tried once")
    old = runs["old"][0].shown()
    expect(len(old) > 2 and "status_display_type" in old[0][1] and all("status_display_type" not in a for _, a in old[1:] if a), "an older one gets what it knows")
    expect("connected" not in runs["silent"][1][1] and "connected" not in runs["nobody"][1][1], "one that never answers counts as not there")
    own = re.search(r'DiscordApplication\[\]="(\d+)"', (ROOT / "port/version.hpp").read_text(encoding="utf-8"))
    expect(own and [w["client_id"] for _, kind, w in runs["good"][0].heard if kind == 0] == [own[1]], "without a number in the settings it is the one of the build")
    expect(any(a and a["details"] == "Title screen" for _, a in runs["good"][0].shown()), f"the menus have a status too: {[a['details'] for _, a in runs['good'][0].shown() if a]}")


def songs(expect):
    """Part 8."""
    pipe = f"gc-test-{os.getpid()}-whole-"
    there = Discord(pipe)
    more = "--free 99 " + " ".join("--set " + s for s in on(pipe))
    run = subprocess.run([sys.executable, str(ROOT / "decomp/tests/test_whole.py"), "--arcade", "--exe", EXE, "--jobs", "6", "--more", more], capture_output=True, text=True, timeout=1500)
    there.end()
    last = [x for x in run.stdout.splitlines() if "plays" in x][-2:]
    expect(run.returncode == 0 and any("0 plays differ" in x for x in last), f"whole songs: {' / '.join(last)}")
    # The games run side by side and fast, a minute of a song in a second, and only one of them at a time gets hold of the pipe.
    told = [a for _, a in there.shown() if a and "timestamps" in a]
    expect(told, f"while Discord was told about songs: {len(told)} of {len(there.shown())} orders")


def main():
    """Runs the test. Exit code 1 with a fault."""
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--songs", action="store_true", help="whole songs too")
    options = options.parse_args()
    faults, print_lock = [], threading.Lock()

    def expect(true, what):
        """Notes a fault unless `true`."""
        with print_lock:
            print(f"{'ok  ' if true else 'FAIL'} {what}".encode("ascii", "backslashreplace").decode(), flush=True)         # titles are Japanese
            if not true:
                faults.append(what)
        return true
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        for part in [pool.submit(whole, expect), pool.submit(others, expect)]:
            part.result()
    if options.songs:
        songs(expect)
    print(f"{len(faults)} faults")
    sys.exit(bool(faults))


if __name__ == "__main__":
    main()
