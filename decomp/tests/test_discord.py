"""The status on Discord, against a stand-in for Discord on this computer. The real one is never asked: the pipe has another name.

    python decomp/tests/test_discord.py            # two minutes
    python decomp/tests/test_discord.py --covers   # only the covers of songs, one minute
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
8. The covers, against a stand-in for MusicBrainz and the Cover Art Archive, which are never asked either: the right release among wrong ones,
   none, one without a picture, a busy server, one that never answers, broken and huge answers, no network, quitting in the middle, a second
   start that asks nobody, a song without an artist, without Discord, and switched off.
9. `--songs`: judge and score of whole songs are the arcade's in every frame while it is on and
   covers are looked for.
"""
import argparse
import concurrent.futures
import ctypes
import datetime
import http.server
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
import urllib.parse
from ctypes import wintypes

from test_link import game_data, song
from test_pc import BUILD, OUT, ROOT

EXE = os.environ.get("GC_EXE", str(BUILD / "Release/gc471_pc.exe"))
NUMBER = "123456789012345678"
HERE = OUT / "discord"
COVER = "https://coverartarchive.org/release-group/"
ICON = COVER + "e528d233-9b53-498e-914d-4d8658dcda4f/front-500"          # the picture without a cover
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


def game(name, options, *sets, card=True, limit=240, files=()):
    """Runs the game. `files` are laid into its profile first: name and content. Returns the exit code, its log, and how long it took."""
    folder = HERE / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    for file, content in files:
        (folder / file).write_bytes(content)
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
    party, picture = activity.get("party"), activity.get("assets")
    if picture is not None and (set(picture) != {"large_image", "large_text"} or not re.fullmatch(re.escape(COVER) + "[0-9a-f-]{36}/front-500", picture["large_image"]) or
                                not 2 <= len(picture["large_text"]) <= 128):
        return False
    return set(activity) <= {"type", "status_display_type", "details", "state", "timestamps", "party", "assets"} and activity["type"] == 0 and all(2 <= len(t) <= 128 for t in texts) and \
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
    expect(len(old) > 2 and "status_display_type" in old[0][1] and all("status_display_type" not in a and "assets" not in a for _, a in old[1:] if a), "an older one gets what it knows")
    expect("connected" not in runs["silent"][1][1] and "connected" not in runs["nobody"][1][1], "one that never answers counts as not there")
    own = re.search(r'DiscordApplication\[\]="(\d+)"', (ROOT / "port/version.hpp").read_text(encoding="utf-8"))
    expect(own and [w["client_id"] for _, kind, w in runs["good"][0].heard if kind == 0] == [own[1]], "without a number in the settings it is the one of the build")
    expect(any(a and a["details"] == "Title screen" and a["assets"]["large_image"] == ICON for _, a in runs["good"][0].shown()), f"the menus have a status too, with the icon: {[a['details'] for _, a in runs['good'][0].shown() if a]}")


def group(n):
    """An id of a release group that nobody has."""
    return f"{n:08x}-0000-4000-8000-000000000000"


def recording(title, artist, *releases, **more):
    """A recording as MusicBrainz sends it. A release is its number, its kind, and other things about it."""
    return dict({"id": group(0), "score": 100, "title": title, "artist-credit": [{"name": artist, "artist": {"name": artist, "aliases": []}}],
                 "releases": [dict({"id": group(99), "title": f"Release {n}", "status": "Official", "date": "2015",
                                    "release-group": {"id": group(n), "title": f"Release {n}", "primary-type": kind.split()[0], "secondary-types": kind.split()[1:]}}, **about)
                              for n, kind, about in releases]}, **more)


TITLE, ARTIST = "マウストゥーマウス", "幽閉サテライト"                      # song 411
# What must not be taken, although most of it stands first or is a single: 1 to 6. The right ones are 7 to 10, and 9 is a single without a picture.
MIXED = {"recordings": [
    recording(TITLE + " (カラオケ)", ARTIST, (1, "Single", {})), recording(TITLE, "幽閉サテライト団", (2, "Single", {})), recording("マウストゥーマウス2", ARTIST, (3, "Single", {})),
    recording(TITLE, "somebody", (4, "Single", {})), recording(TITLE, ARTIST, (5, "Single", {"title": "幽閉サテライト Tribute"}), (6, "Single", {}), disambiguation="cover"),
    recording(TITLE, ARTIST, (7, "Album Compilation", {"date": "2010"}), (8, "Album", {}), (10, "Album", {"date": "2012"})),
    recording("ﾏｳｽﾄｩｰﾏｳｽ (feat. senya)", "senya & " + ARTIST, (9, "Single", {}), **{"artist-credit": [{"name": "senya", "joinphrase": " & ", "artist": {"name": "senya"}},
              {"name": "Yuuhei Satellite", "artist": {"name": "Yuuhei Satellite", "aliases": [{"name": ARTIST}]}}]})]}


class Servers:
    """MusicBrainz and the Cover Art Archive, or something worse."""

    def __init__(self, way="good", answer=MIXED, pictures=(7, 8, 10)):
        """`way`: good, busy (the first two questions are refused), silent, broken, huge, slow, or down for no server at all."""
        self.way, self.asked, self.over = way, [], False
        outer = self

        class Handler(http.server.BaseHTTPRequestHandler):
            """Answers one question."""

            def log_message(self, *_):
                """Says nothing."""

            def reply(self, code, body=b"", **headers):
                """An answer."""
                self.send_response(code)
                for n, v in headers.items():
                    self.send_header(n.replace("_", "-"), v)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                if self.command != "HEAD":
                    self.wfile.write(body)

            def do_HEAD(self):
                """The archive: a redirect when there is a picture. Nobody may follow it."""
                outer.asked.append((time.time(), "HEAD", self.path, self.headers.get("User-Agent", "")))
                there = any(self.path == f"/release-group/{group(n)}/front-500" for n in pictures)
                self.reply(307 if there else 404, **({"Location": "/must-not-be-asked"} if there else {}))

            def do_GET(self):
                """MusicBrainz."""
                outer.asked.append((time.time(), "GET", self.path, self.headers.get("User-Agent", "")))
                good = json.dumps(answer).encode()
                try:
                    if outer.way == "busy" and len(outer.asked) < 3:
                        self.reply(503, b'{"error": "busy"}', Retry_After="1")
                    elif outer.way == "silent":
                        while not outer.over:
                            time.sleep(.05)
                    elif outer.way == "slow":                          # one letter after the other, without an end
                        self.send_response(200)
                        self.end_headers()
                        while not outer.over:
                            self.wfile.write(b" ")
                            time.sleep(.05)
                    else:
                        self.reply(200, good[:-40] if outer.way == "broken" else good + b" " * (8 << 20) if outer.way == "huge" else good)
                except OSError:                                        # the game has given up
                    pass
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.server.daemon_threads, self.server.block_on_close = True, False
        self.port = self.server.server_address[1]
        if way == "down":
            self.server.server_close()
        else:
            threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def end(self):
        """Stops."""
        self.over = True
        if self.way != "down":
            self.server.shutdown()
            self.server.server_close()


def covers(expect):
    """Part 8, side by side in real time."""
    base = f"gc-test-{os.getpid()}-cover-"
    today = datetime.datetime.now(datetime.timezone.utc).date()        # as the game writes it
    old = today - datetime.timedelta(days=31)

    def run(name, way="good", what="411:2", sets=(), frames=720, kept=None, **server):
        """One game with a song. Returns what Discord was shown, the questions, the log, the kept results, and the exit code with the time."""
        there, servers = Discord(base + name + "-"), Servers(way, **server)
        start, more = song(what, frames)
        code, log, took = game("cover-" + name, start, *more, *on(base + name + "-"), "discord.covers=1", f"covers.server=http://127.0.0.1:{servers.port}", *sets,
                               files=[("covers.tsv", kept.encode())] if kept else [])
        servers.end()
        there.end()
        file = HERE / ("cover-" + name) / "covers.tsv"
        return there.shown(), servers.asked, log, file.read_text() if file.exists() else None, (code, took)
    line = f"411\t{COVER}{group(8)}/front-500\t2020-01-02\n"
    jobs = {"found": lambda: run("found"), "none": lambda: run("none", answer={"recordings": MIXED["recordings"][:5]}), "bare": lambda: run("bare", pictures=()),
            "busy": lambda: run("busy", "busy"), "silent": lambda: run("silent", "silent", frames=1200), "quit": lambda: run("quit", "slow", frames=420),
            "broken": lambda: run("broken", "broken"), "huge": lambda: run("huge", "huge"), "down": lambda: run("down", "down"),
            "kept": lambda: run("kept", kept=line), "kept-none": lambda: run("kept-none", kept=f"411\tnone\t{today}\n"), "old-none": lambda: run("old-none", kept=f"411\tnone\t{old}\n"),
            "damaged": lambda: run("damaged", kept=f"\0\0\n411\thttp://127.0.0.1/x.png\t{today}\n411\t{COVER}../../x/front-500\t{today}\n411\tnone\t9999-99-99\n-1\tnone\t\n"),
            "off": lambda: run("off", sets=("discord.covers=0",), kept=line), "no-status": lambda: run("no-status", sets=("discord.status=0",)), "no-artist": lambda: run("no-artist", what="64:2"),
            "no-discord": lambda: run("no-discord", sets=("discord.pipe=gc-test-nobody-",))}
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        runs = {n: f.result() for n, f in {n: pool.submit(j) for n, j in jobs.items()}.items()}

    def pictures(name):
        """The address of the picture in every status during the song."""
        return [a.get("assets", {}).get("large_image") for _, a in runs[name][0] if a and TITLE in a["details"]]

    def paths(name):
        """How often MusicBrainz was asked, and which releases the archive, by number."""
        return sum(q[1] == "GET" for q in runs[name][1]), [int(q[2].split("/")[2][:8], 16) for q in runs[name][1] if q[1] == "HEAD"]
    usual = runs["off"][4][1]
    for name, (shown, asked, log, _, (code, took)) in runs.items():
        expect(code == 0 and log.rstrip().endswith("Ended") and all(well_formed(a) for _, a in shown), f"covers, {name}: ends cleanly after {took:.0f} s, exit {code}, {len(asked)} questions")
    right = f"{COVER}{group(10)}/front-500"
    shown, asked, log, kept, _ = runs["found"]
    if expect(asked and asked[0][1] == "GET", "MusicBrainz is asked first"):
        where = urllib.parse.urlsplit(asked[0][2])
        want = urllib.parse.parse_qs(where.query)
        expect(where.path == "/ws/2/recording" and want == {"fmt": ["json"], "limit": ["15"], "query": [f'recording:("{TITLE}") AND artist:("{ARTIST}")']}, f"for title and artist: {want}")
        expect(all(re.fullmatch(r"GrooveCoasterPC/\d+ \( https://github.com/[\w/-]+ \)", q[3]) for q in asked), "with the name of the program")
    expect(paths("found") == (1, [9, 10]), f"the single without a picture, then the older album, and nothing wrong before them: {paths('found')}")
    texts = {a["assets"]["large_image"]: a["assets"]["large_text"] for _, a in shown if a}
    expect(pictures("found")[:1] == [ICON] and pictures("found")[-1] == right and texts == {ICON: "Groove Coaster 4MAX", right: TITLE},
           f"the status goes out at once with the game's icon, and again with the cover: {pictures('found')}")
    apart = [b[0] - a[0] for a, b in zip(shown[:-1], shown[1:]) if b[1]]
    expect(min(apart) > 3.8, f"still never more often than every four seconds: {min(apart):.1f} s")
    expect(kept and re.fullmatch(rf"411\t{re.escape(right)}\t{today}", kept.strip()), f"it is kept: {kept}")
    expect(TITLE not in log, "the log does not have the title")
    for name, why in (("none", (1, [])), ("bare", (1, [9, 10, 8, 7]))):
        expect(paths(name) == why and set(pictures(name)) == {ICON} and runs[name][3] == f"411\tnone\t{today}\n", f"{name}: the icon, and that is kept: {paths(name)}, {runs[name][3]!r}")
    asks = [q[0] for q in runs["busy"][1] if q[1] == "GET"]
    expect(len(asks) == 3 and min(b - a for a, b in zip(asks, asks[1:])) >= 1 and pictures("busy")[-1:] == [right], f"a busy server is asked again, not faster than once a second: {[round(b - a, 1) for a, b in zip(asks, asks[1:])]}")
    for name in ("silent", "quit", "broken", "huge", "down"):
        expect(set(pictures(name)) == {ICON} and runs[name][3] is None and paths(name)[1] == [] and paths(name)[0] == (name != "down"), f"{name}: the icon, nothing is kept, and it is not asked again and again")
    expect("does not answer" in runs["silent"][2] and "makes no sense" in runs["broken"][2], "the log says why")
    expect("does not answer" not in runs["quit"][2] and runs["quit"][1] and runs["quit"][4][1] < usual - 300 / 60 + 3, f"quitting in the middle of an answer takes no longer: {runs['quit'][4][1]:.1f} s, {usual:.1f} s for 300 frames more")
    expect(runs["kept"][1] == [] and pictures("kept") and set(pictures("kept")) == {f"{COVER}{group(8)}/front-500"}, "what is kept is shown at once, and nobody is asked")
    expect(runs["kept-none"][1] == [] and set(pictures("kept-none")) == {ICON}, "the same when there was none")
    expect(pictures("old-none")[-1:] == [right], "after 30 days it is asked again")
    expect(pictures("damaged")[-1:] == [right], "a damaged file is no harm")
    expect(runs["off"][1] == [] and set(pictures("off")) == {ICON}, "switched off: no question, and the icon")
    expect(runs["no-status"][1] == [] and runs["no-status"][0] == [], "the same without the status")
    expect(runs["no-discord"][1] == [], "nobody is asked when Discord does not run")
    expect(runs["no-artist"][1] == [] and any(a and "V.I.P" in a["details"] for _, a in runs["no-artist"][0]), "no question for a song without an artist")


def songs(expect):
    """Part 9."""
    pipe = f"gc-test-{os.getpid()}-whole-"
    there, servers = Discord(pipe), Servers(answer={"recordings": []})
    more = "--free 99 " + " ".join("--set " + s for s in (*on(pipe), "discord.covers=1", f"covers.server=http://127.0.0.1:{servers.port}"))
    run = subprocess.run([sys.executable, str(ROOT / "decomp/tests/test_whole.py"), "--arcade", "--exe", EXE, "--jobs", "6", "--more", more], capture_output=True, text=True, timeout=1500)
    there.end()
    servers.end()
    last = [x for x in run.stdout.splitlines() if "plays" in x][-2:]
    expect(run.returncode == 0 and any("0 plays differ" in x for x in last), f"whole songs: {' / '.join(last)}")
    # The games run side by side and fast, a minute of a song in a second, and only one of them at a time gets hold of the pipe.
    told = [a for _, a in there.shown() if a and "timestamps" in a]
    expect(told, f"while Discord was told about songs: {len(told)} of {len(there.shown())} orders")
    expect(servers.asked, f"and covers were looked for: {len(servers.asked)} questions")


def main():
    """Runs the test. Exit code 1 with a fault."""
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--covers", action="store_true", help="only the covers")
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
    if not options.covers:
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            for part in [pool.submit(whole, expect), pool.submit(others, expect)]:
                part.result()
    covers(expect)
    if options.songs:
        songs(expect)
    print(f"{len(faults)} faults")
    sys.exit(bool(faults))


if __name__ == "__main__":
    main()
