"""Link Play over a real network connection: several games on this computer play together in rooms.

    python decomp/tests/test_room.py              # about 6 minutes
    python decomp/tests/test_room.py --only lag   # one part

Build gc471_pc and soft9 first, and run `test_pc.py` once, whose card is used. Never needs a display, and nothing can come in from outside:
all connections stay on this computer. Every player is a whole game with a folder of its own. They find each other by the code of the room,
connect to the relay in the host's game, and play in real time with imperfect presses. In most parts something stands between them that
does what a bad network does.

1. plain: two players, two matches one after the other, with different difficulties.
2. four: four players.
3. lag: 90 ms each way, and up to 60 more that change all the time.
4. loss: as on a line that loses packets: now and then everything stands still for 0.2 to 0.5 seconds.
5. cut: the connection is cut in the middle of the song, twice, once for longer than a friend is shown. It comes back by itself.
6. guest: the guest's game is ended from outside in the song.
7. host: the same with the host's game, in which the relay is.
8. leave: the guest leaves the song.
9. menus: the same by hand, through the menus: one player hosts and chooses the song, the other types the code. Both say that they are ready,
   meet before the song and see it begin.
10. strangers: a wrong code, a fifth player, another version, noise and lies from a player who does not follow the rules.
11. internet: three players in a room for the internet. One comes over a slow line on which somebody listens, one finds the host among several
    addresses. The router is `fake_router.py`.
12. talk: two players who are only this test use the talk and the queue of a real host: texts, stickers, songs that are added, taken out,
    too many, not theirs, and everything in a form that is wrong.
15. early: the host's game ends at the beginning of a long song in a room for the internet. The friend finishes it, sees the result, goes into
    another room, and his game ends as it should.
16. goes: the host leaves the match on the screen for the difficulty. The other one still gets his song.
17. liar: a host who is only this test begins a match without a song, tells wild numbers, and names songs that nobody has. Then a true one runs.
18. left: a router that keeps ports open for ever. A game that was ended from outside leaves its port open, and the next one closes it.
14. browse: the page that finds songs, by hand in a real host's room, alone and in a wide window. Each choice comes into the queue once, the
    page goes on where it was left, a text that was begun stays, and friends are heard meanwhile.
13. doors: strangers at the open port of such a room: silent ones, wrong rooms, noise, floods, and one who knows the room but not its secret.

In every match the friend's play, as his hidden copy shows it, has to be his own: a sum over all that judge and score know is compared every
half a second. What a player pressed himself is recorded as always, and gives the same song in every frame again.
"""
import argparse
import base64
import concurrent.futures
import hashlib
import os
import pathlib
import random
import re
import shutil
import socket
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import test_link  # noqa: E402
import test_records  # noqa: E402
from fake_router import Router  # noqa: E402
from test_seal import LETTERS, Seal  # noqa: E402
from test_link import OUT, ROOT, compare, game_data, presses, songs, watch  # noqa: E402

HERE = OUT / f"room-{os.getpid()}"
EXE = ROOT / "build/Win32/Release/gc471_pc.exe"
VERSION = 2                                                            # kRoomVersion
SONGS = "411"                                                          # a short one
ports = iter(range(47200 + os.getpid() % 90 * 20, 49150))               # below those that Windows gives away by itself


def look_up(look, code, wait=60.0):
    """Asks for a code as the game does. Returns the port of its relay, or None."""
    end = time.time() + wait
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.settimeout(.3)
        while time.time() < end:
            try:
                s.sendto(f"GC4MAX-LINK? 1 {code}".encode(), ("127.0.0.1", look))
                answer = s.recv(200).decode().split()
                if answer[:3] == ["GC4MAX-LINK!", "1", code]:
                    return int(answer[3])
            except OSError:
                time.sleep(.1)
    return None


class BadNetwork:
    """Stands between a player and the relay. Bytes keep their order, as they do on every connection of this kind."""

    def __init__(self, look, code, delay=0.0, wobble=0.0, stalls=0.0, seed=1, to=None):
        """delay and wobble are seconds each way. stalls is how often in a second everything stands still. `to` is the relay's port if it is known."""
        self.to, self.heard = to, bytearray()
        self.look, self.code, self.delay, self.wobble, self.stalls = look, code, delay, wobble, stalls
        self.dice, self.closed, self.pairs, self.refuses, self.connections, self.waits = random.Random(seed), False, [], False, 0, 0
        self.door = socket.create_server(("127.0.0.1", 0))
        self.port = self.door.getsockname()[1]
        threading.Thread(target=self.accept, daemon=True).start()

    def accept(self):
        """Takes connections."""
        while not self.closed:
            try:
                a, _ = self.door.accept()
            except OSError:
                return
            if self.refuses:
                a.close()
                continue
            port = self.to or look_up(self.look, self.code)
            if not port:
                a.close()
                continue
            b = socket.create_connection(("127.0.0.1", port))
            self.connections += 1
            self.pairs.append((a, b))
            for x, y in ((a, b), (b, a)):
                x.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                threading.Thread(target=self.carry, args=(x, y), daemon=True).start()

    def carry(self, x, y):
        """Carries bytes from one to the other, each piece at its time."""
        pieces, more, over = [], threading.Condition(), [False]

        def deliver():
            """Hands the pieces over."""
            while True:
                with more:
                    while not pieces and not over[0]:
                        more.wait()
                    if not pieces:
                        break
                    due, data = pieces.pop(0)
                time.sleep(max(0, due - time.time()))
                try:
                    y.sendall(data)
                except OSError:
                    break
            for s in (x, y):
                try:
                    s.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
        threading.Thread(target=deliver, daemon=True).start()
        last = stands = 0.0
        while True:
            try:
                data = x.recv(65536)
            except OSError:
                data = b""
            now = time.time()
            self.heard += data
            if not data:
                with more:
                    over[0] = True
                    more.notify()
                return
            if self.stalls and now > stands and self.dice.random() < self.stalls / 10:   # about ten pieces come in a second
                stands = now + self.dice.uniform(.2, .5)
                self.waits += 1
            last = max(last, stands, now + self.delay + self.dice.random() * self.wobble)
            with more:
                pieces.append((last, data))
                more.notify()

    def cut(self):
        """Cuts all connections."""
        pairs, self.pairs = self.pairs, []
        for pair in pairs:
            for s in pair:
                try:
                    s.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

    def close(self):
        """Ends it."""
        self.closed = True
        self.door.close()
        self.cut()


class Player:
    """A running game with a test player who goes into a room by himself."""
    all = []                                                           # every one that was started

    def __init__(self, name, look, seed, *sets, code="TESTAA", host=False, rounds=1, options=(), blind=True):
        """Starts it."""
        self.folder = HERE / name
        self.folder.mkdir(parents=True)
        shutil.copyfile(OUT / "pc/card.sav", self.folder / "arcade.sav")
        env = dict(game_data(), **{k: str(self.folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}, **({"SOFT9_BLIND": "1"} if blind else {}))
        all_ = ["link.auto=1", "link.here=1", f"link.look={look}", f"link.rounds={rounds}", "picture.wide=1", "wide.width=3440", "wide.height=1440", "wide.always=1",
                f"link.trace={self.folder / 'trace.bin'}", f"link.code={code}" if host else f"link.join={code}", *([f"link.songs={SONGS}"] if host else []), *sets]
        self.process = subprocess.Popen([str(HERE / "exe/gc471_pc.exe"), "--profile", str(self.folder), "--quick", "--free", "99", *map(str, options),
                                         *[x for s in all_ for x in ("--set", s)], *presses(seed)], env=env, cwd=self.folder)
        Player.all.append(self)

    def log(self):
        """What it has written so far."""
        try:
            return (self.folder / "arcade.log").read_text(errors="replace")
        except OSError:
            return ""

    def reach(self, text, wait=150.0):
        """Waits until this is in the log. False when it does not come."""
        end = time.time() + wait
        while time.time() < end:
            if re.search(text, self.log()):
                return True
            if self.process.poll() is not None:
                return bool(re.search(text, self.log()))
            time.sleep(.05)
        return False

    def finish(self, wait=200.0):
        """Waits for its end. Returns the exit code."""
        try:
            return self.process.wait(wait)
        except subprocess.TimeoutExpired:
            self.process.kill()
            return "timeout"

    def results(self):
        """Own points in each match."""
        return {int(n): int(p) for n, p in re.findall(r"Link: match (\d+), own result (\d+) points", self.log())}

    def friends(self):
        """Points of the others: {(match, seat): points}."""
        return {(int(n), int(s)): int(p) for n, s, p in re.findall(r"Link: match (\d+), seat (\d) has (\d+) points", self.log())}

    def shown(self):
        """For each friend: pictures, how many frames he was behind, pictures of the window without him, checks wrong and right."""
        return [(int(a), float(b), int(c), int(d), int(e), int(f)) for a, b, c, d, e, f in re.findall(
            r"Friend \d: (\d+) different pictures, ([\d.]+) frames behind, \d+ at most, (\d+) times none; (\d+) checks were wrong, (\d+) right; shown (\d+)", self.log())]

    def begins(self):
        """Clock at the beginning of each song, in ms."""
        return [int(t) for t in re.findall(r"Link: the song of match \d+ runs, clock (\d+) ms", self.log())]

    def recorded(self):
        """Plays the recorded files again. Returns frames, frames that differ, plays that are not complete, and how many files there were."""
        files = sorted((self.folder / "plays").glob("*.gcplay"))
        again, code, _ = watch(self.folder.name + "-again", files)
        made = [s for s in songs(self.folder / "trace.bin") if len(s[1]) > 1000]
        frames, wrong, short = compare(made, again)
        return frames, wrong, short + (code != 0), len(files)


def text(players):
    """How the friends were seen, for the report."""
    return "; ".join(", ".join(f"{p[0]} pictures, {p[1]:.0f} frames behind on average, {p[5]} at most, {p[4]} checks right, {p[3]} wrong" for p in x.shown()) or "no friend shown" for x in players)


def agree(players, rounds=1):
    """Whether all finished every match, and everybody knows the points of everybody."""
    good = all(len(p.results()) == rounds for p in players)
    for seat, p in enumerate(players):
        for other in players:
            if other is not p:
                good &= all(other.friends().get((n, seat)) == points for n, points in p.results().items())
    return good


def right(players, least=40):
    """Whether every friend was shown, and his play was his own."""
    return all(p.shown() and all(s[3] == 0 and s[4] >= least and s[0] > 500 for s in p.shown()) for p in players)


def plain(expect):
    """Part 1."""
    look = next(ports)
    players = [Player("plain-host", look, 1, "link.difficulty=2", host=True, rounds=2), Player("plain-guest", look, 2, "link.difficulty=1", rounds=2)]
    codes = [p.finish(330) for p in players]
    apart = [abs(a - b) for a, b in zip(*(p.begins() for p in players))]
    expect(codes == [0, 0] and agree(players, 2) and right(players, 80) and len(apart) == 2 and max(apart) < 150 and players[0].results() != players[1].results(),
           f"two players, two matches: exit codes {codes}, points {[list(p.results().values()) for p in players]}, the songs began {apart} ms apart; {text(players)}")
    for p in players:
        frames, wrong, short, files = p.recorded()
        expect(frames > 5000 and not wrong and not short and files == 2, f"{p.folder.name}: {files} own plays give the same judge and score again: {frames} frames, {wrong} differ")


def four(expect):
    """Part 2."""
    look = next(ports)
    players = [Player("four-0", look, 11, "link.difficulty=2", "link.players=4", host=True)]
    for n in (1, 2, 3):
        players[0].reach("a room is open") if n == 1 else players[0].reach(f"seat {n - 1} is a player")
        players.append(Player(f"four-{n}", look, 11 + n, f"link.difficulty={n - 1}"))
    codes = [p.finish() for p in players]
    starts = [p.begins()[0] if p.begins() else 0 for p in players]
    expect(codes == [0] * 4 and agree(players) and right(players) and all(len(p.shown()) == 3 for p in players) and max(starts) - min(starts) < 150,
           f"four players: exit codes {codes}, points {[list(p.results().values()) for p in players]}, the songs began within {max(starts) - min(starts)} ms; {text(players[:1])}")


def through(name, expect, **bad):
    """Parts 3 and 4."""
    look = next(ports)
    net = BadNetwork(look, "TESTAA", **bad)
    host = Player(f"{name}-host", look, 21, "link.difficulty=2", host=True)
    host.reach("a room is open")
    guest = Player(f"{name}-guest", look, 22, "link.difficulty=1", "link.name=SPYNAME", f"link.via=ws://127.0.0.1:{net.port}")
    codes = [p.finish() for p in (host, guest)]
    net.close()
    expect(b"cSPYNAME"[1:] in unmasked(net.heard), f"{name}: at home the line can be read, so the test of the encryption would notice that")
    apart = [abs(a - b) for a, b in zip(host.begins(), guest.begins())]
    expect(codes == [0, 0] and agree([host, guest]) and right([host, guest]) and net.connections == 1 and apart and apart[0] < 150 and (not bad.get("stalls") or net.waits > 5),
           f"{name}: exit codes {codes}, {net.waits} times it stood still, the songs began {apart} ms apart; {text([host, guest])}")


def unmasked(data):
    """What somebody reads who listens on a line and knows the language of the relay: the messages of both sides, one after the other."""
    out, at = bytearray(data), 0
    while (at := data.find(b"\x82", at)) >= 0 and at + 2 <= len(data):
        masked, size, head = data[at + 1] & 128, data[at + 1] & 127, at + 2
        if size == 126:
            size, head = int.from_bytes(data[head:head + 2], "big"), head + 2
        if masked:
            mask = data[head:head + 4]
            out += bytes(b ^ mask[i & 3] for i, b in enumerate(data[head + 4:head + 4 + size]) if len(mask) == 4)
        at += 1
    return bytes(out)


def invited(name, look, router, *sets):
    """Starts a host for the internet. Returns the player and his invitation."""
    note = HERE / f"{name}.txt"
    host = Player(name, look, 71, "link.internet=1", f"link.port={next(ports)}", f"link.router={router.ask}", f"link.tell={note}", *sets, host=True)
    end = time.time() + 90
    while not note.exists() and time.time() < end and host.process.poll() is None:
        time.sleep(.05)
    return host, note.read_text() if note.exists() else ""


def internet(expect):
    """Part 11."""
    look, router = next(ports), Router()
    host, invitation = invited("internet-host", look, router, "link.difficulty=2", "link.players=3")
    port = int(re.search(r"for the internet is open on port (\d+)", host.log())[1])
    opened = dict(router.open)
    net = BadNetwork(look, "", delay=.06, wobble=.03, to=port)
    slow = Player("internet-slow", look, 72, "link.difficulty=1", "link.name=SPYNAME", f"link.via=ws://127.0.0.1:{net.port}", code=invitation)
    host.reach("seat 1 is a player")
    near = Player("internet-near", look, 73, "link.difficulty=0", code=f"Join:{invitation}")
    players = [host, slow, near]
    codes = [p.finish() for p in players]
    net.close()
    starts = [p.begins()[0] if p.begins() else 0 for p in players]
    expect(codes == [0] * 3 and agree(players) and right(players) and all(len(p.shown()) == 2 for p in players) and max(starts) - min(starts) < 150,
           f"internet: exit codes {codes}, points {[list(p.results().values()) for p in players]}, the songs began within {max(starts) - min(starts)} ms; {text(players[:2])}")
    line, logs = unmasked(net.heard), "".join(p.log() for p in players)
    expect(len(line) > 20000 and b"SPYNAME" not in line and invitation.encode() not in line and "is not genuine" not in logs, f"internet: {len(line)} bytes of the line do not show the player's name")
    expect(opened == {port: ("127.0.0.1", port, 3600)} and not router.open and "203.0.113" not in logs and invitation[6:20] not in logs,
           f"internet: the router opened port {port} and closed it in the end, and no log has the address or the invitation")
    router.close()


def doors(expect):
    """Part 12."""
    look, router = next(ports), Router()
    host, invitation = invited("doors-host", look, router, "link.difficulty=2", "link.players=4")
    port = int(re.search(r"for the internet is open on port (\d+)", host.log())[1])
    room = Seal(base64.b32decode(invitation[6:].translate(str.maketrans(LETTERS, "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567")) + "=" * (-len(invitation[6:]) % 8))[1:17]).room
    dice = random.Random(12)
    silent = [socket.create_connection(("127.0.0.1", port)) for _ in range(40)]
    status = [Stranger(port, c).status for c in ("TESTAA", "0" * 32, room[:-1], room.upper(), room + "0", "")]
    nobody = look_up(look, room, 1) or look_up(look, "TESTAA", 1)
    for n in range(60):
        with socket.create_connection(("127.0.0.1", port)) as s:
            s.sendall(bytes(dice.randrange(256) for _ in range(dice.randrange(1, 9000))) if n % 2 else b"GET /v1/" + b"A" * dice.randrange(9000))
    expect(status == [404] * 5 + [404] and nobody is None and host.process.poll() is None, f"doors: {status} for wrong rooms, nobody answers to a search, and noise does no harm")
    guest = Player("doors-guest", look, 74, "link.difficulty=1", code=invitation)
    came = host.reach("seat 1 is a player", 60)
    for s in silent:
        s.close()
    # Somebody has heard the name of the room on the line. He gets a seat, but not a word.
    spy = Stranger(port, room)
    time.sleep(1)
    spy.s.setblocking(False)
    heard = spy.got
    try:
        while more := spy.s.recv(65536):
            heard += more
    except OSError:
        pass
    parts, at = [], 0
    while at + 2 <= len(heard):
        size, head = heard[at + 1] & 127, 2
        if size == 126:
            size, head = int.from_bytes(heard[at + 2:at + 4], "big"), 4
        parts.append(heard[at + head:at + head + size])
        at += head + size
    sealed = [p[2:] for p in parts if p[:1] == b"M"]
    spy.s.setblocking(True)
    for p in sealed + [b"c" + number(1) + number(1) + number(3) + b"SPY" + number(0) * 3, b"g" + number(5) + number(1), b"", bytes(41)]:
        spy.send(b"A" + p)
        spy.send(b"T\0" + p)
    pings = 0
    flood = Stranger(port, room)
    while pings < 5000 and flood.send(b"x" * 100, kind=9):
        pings += 1
    time.sleep(1)
    log = host.log()
    expect(came and spy.status == 101 and len(sealed) >= 2 and not any(b"HOST" in p for p in sealed) and "is not genuine" in log and "seat 2 is a player" not in log and pings < 5000
           and host.process.poll() is None and guest.process.poll() is None,
           f"doors: a friend comes in past 40 silent strangers; who knows the room without its secret gets {len(sealed)} messages that he cannot read, and his own do not count; a flood ends after {pings}")
    host.process.kill()
    guest.process.kill()
    router.close()


def lag(expect):
    """Part 3."""
    through("lag", expect, delay=.09, wobble=.06)


def loss(expect):
    """Part 4."""
    through("loss", expect, delay=.04, wobble=.02, stalls=.4)


def cut(expect):
    """Part 5."""
    look = next(ports)
    net = BadNetwork(look, "TESTAA", delay=.03)
    host = Player("cut-host", look, 31, "link.difficulty=2", host=True)
    host.reach("a room is open")
    guest = Player("cut-guest", look, 32, "link.difficulty=1", f"link.via=ws://127.0.0.1:{net.port}")
    ran = guest.reach("the song of match 1 runs")
    time.sleep(15)
    net.cut()
    time.sleep(15)
    net.refuses = True
    net.cut()
    time.sleep(5)
    net.refuses = False
    codes = [p.finish() for p in (host, guest)]
    net.close()
    lost = guest.log().count("Link: the connection is lost") + guest.log().count("the relay has closed")
    expect(ran and codes == [0, 0] and agree([host, guest]) and right([host, guest]) and net.connections == 3 and lost >= 2,
           f"cut: exit codes {codes}, {net.connections} connections, both have all results; {text([host, guest])}")


def ended(name, expect, who):
    """Parts 6 to 8."""
    look = next(ports)
    host = Player(f"{name}-host", look, 41, "link.difficulty=2", host=True)
    host.reach("a room is open")
    guest = Player(f"{name}-guest", look, 42, "link.difficulty=1", *(["link.leave=900"] if name == "leave" else []))
    players = [host, guest]
    if name == "leave":
        codes = [p.finish() for p in players]
        stays, leaves = host, guest
        fine = codes == [0, 0] and "The player leaves song" in guest.log() and not guest.results()
    else:
        leaves, stays = players[who], players[1 - who]
        ran = leaves.reach("the song of match 1 runs")
        time.sleep(15)
        leaves.process.kill()
        leaves.process.wait()
        codes = [stays.finish()]
        fine = ran and codes == [0]
    frames, wrong, short, files = stays.recorded()
    expect(fine and len(stays.results()) == 1 and frames > 2500 and not wrong and not short and all(s[3] == 0 and s[4] > 15 for s in stays.shown()) and stays.shown(),
           f"{name}: exit code {codes}, the other one finishes with {list(stays.results().values())} points, {frames} frames of his play, {wrong} differ; {text([stays])}")


def guest_ends(expect):
    """Part 6."""
    ended("guest", expect, 1)


def host_ends(expect):
    """Part 7."""
    ended("host", expect, 0)


def leave(expect):
    """Part 8."""
    ended("leave", expect, 1)


def early(expect):
    """Part 15."""
    look, router = next(ports), Router()
    host, invitation = invited("early-host", look, router, "link.difficulty=2", "link.players=2", "link.songs=184")
    guest = Player("early-guest", look, 75, "link.difficulty=1", code=invitation)
    ran = guest.reach("the song of match 1 runs")
    time.sleep(3)
    host.process.kill()
    host.process.wait()
    code = guest.finish(300)
    expect(ran and code == 0 and list(guest.results()) == [1] and "Stopped" not in guest.log(),
           f"early: the friend plays on without the host, {list(guest.results().values())} points, exit code {code}")
    router.close()


def goes(expect):
    """Part 16."""
    look = next(ports)
    # His menu opens on the screen for the difficulty. The third line from below is "Leave the match".
    host = Player("goes-host", look, 76, "link.difficulty=2", host=True, rounds=5, options=("--repeat", "CDifficultyTask+40-43:100000:1024", "--panel", "UUUB"))
    host.reach("a room is open")
    guest = Player("goes-guest", look, 77, "link.difficulty=1", rounds=5)
    left = host.reach("leaves match 1")
    ran = guest.reach("the song of match 1 runs", 60)
    alive = host.process.poll() is None and guest.process.poll() is None
    expect(left and ran and alive and "the connection is lost" not in guest.log(), f"goes: the host leaves before the song, and the other one plays it: {left}, {ran}")
    for p in (host, guest):
        p.process.kill()


class Liar:
    """A host with a relay of its own, who is only this test. Speaks with one game."""

    def __init__(self):
        """Opens a port."""
        self.ear = socket.create_server(("127.0.0.1", 0))
        self.port, self.s = self.ear.getsockname()[1], None

    def welcome(self):
        """Lets the game in as the second player. Everything that it says is read and forgotten."""
        self.ear.settimeout(90)
        self.s, _ = self.ear.accept()
        head = b""
        while b"\r\n\r\n" not in head:
            head += self.s.recv(4096)
        key = re.search(rb"Sec-WebSocket-Key: *(\S+)", head, re.I)[1]
        accept = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest()).decode()
        self.s.sendall(f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {accept}\r\n\r\n".encode())
        threading.Thread(target=self.forget, daemon=True).start()
        self.frame(b"W\x01\x03")

    def forget(self):
        """Reads."""
        try:
            while self.s.recv(65536):
                pass
        except OSError:
            pass

    def frame(self, data):
        """Something from the relay."""
        self.s.sendall(b"\x82" + (bytes([len(data)]) if len(data) < 126 else b"\x7e" + struct.pack(">H", len(data))) + data)

    def say(self, letter, *numbers):
        """A message of the host."""
        self.frame(b"M\x00" + letter + b"".join(map(number, numbers)))


def liar(expect):
    """Part 17."""
    false = Liar()
    guest = Player("liar-guest", next(ports), 78, "link.difficulty=1", f"link.relay=ws://127.0.0.1:{false.port}")
    false.welcome()
    false.frame(b"M\x00c" + number(VERSION) + number(1) + number(4) + b"LIAR" + number(6) + number(2) + number(2))
    false.say(b"s", 3, 0, 0, 2, 5, 0)
    false.say(b"g", 0, 0)                                              # no song, and then a match with it
    false.say(b"b", 5, 0xffffffff, 15)
    time.sleep(2)
    for song in (40001, 65536, 1, 900):                                # songs that nobody has, and one that is none
        false.say(b"g", song, 6)
    false.say(b"s", 3, 0, 0xfffffe, 2, 5, 0)                           # numbers from which nobody could go on
    false.say(b"g", 412, 0xfffffe)
    false.say(b"b", 0xffffff, 411, 3)
    time.sleep(3)
    alive = guest.process.poll() is None
    false.say(b"g", 412, 7)
    known = guest.reach("the song is 411")
    time.sleep(2)
    false.say(b"b", 8, 411, 3)
    begins = guest.reach("match 8 begins, song 411")
    false.say(b"o", 8, 1)
    ran = guest.reach("the song of match 8 runs", 60)
    log = guest.log()
    expect(alive and known and begins and ran and "match 5 begins without this player" in log and "match 16777215" not in log and "Stopped" not in log,
           f"liar: matches without a song and wild numbers do nothing, and a true match still runs: {alive}, {known}, {begins}, {ran}")
    guest.process.kill()


def left_open(expect):
    """Part 18."""
    look, router = next(ports), Router(permanent=True)
    host, _ = invited("left-host", look, router)
    port = int(re.search(r"for the internet is open on port (\d+)", host.log())[1])
    noted = False
    for _ in range(100):
        noted = f"link.left={port}" in (host.folder / "pc.ini").read_text()
        if noted:
            break
        time.sleep(.05)
    host.process.kill()
    host.process.wait()
    stays = port in router.open
    after = Player("left-after", look, 79, "link.auto=0", f"link.left={port}", f"link.router={router.ask}")
    closed = after.reach(f"port {port} is closed again", 60)
    time.sleep(.5)
    expect(noted and stays and closed and not router.open and "link.left=0" in (after.folder / "pc.ini").read_text(), f"left: the port of a game that was ended is closed by the next one: {noted}, {stays}, {closed}")
    # A port that somebody else has got meanwhile stays his.
    after.process.kill()
    router.open[port], router.names[port] = ("127.0.0.9", port, 0), "Somebody else"
    other = Player("left-other", look, 80, "link.auto=0", f"link.left={port}", f"link.router={router.ask}")
    other.reach("Start CSelectMusicTask")
    time.sleep(2)
    expect(port in router.open and "link.left=0" in (other.folder / "pc.ini").read_text(), "left: a port that belongs to somebody else now is left alone")
    other.process.kill()
    router.close()


def menus(expect):
    """Part 9."""
    look = next(ports)
    # The menu opens in the song list. Its sixth line is Link Play. A dot is a pause of eight frames.
    opens = ("--list", "U" * 400, "--repeat", "CSelectMusicTask+1400-1403:100000:1024", "--shots", 40)

    def one(name, letters, *sets, host=False):
        """A player who uses the menus."""
        folder = HERE / f"{name}-pictures"
        folder.mkdir()
        return Player(name, look, 61 + host, "link.auto=0", "link.test=1", "picture.wide=0", "wide.width=0", "wide.always=0", "test.from=3900", *sets, host=host, blind=False,
                      options=(*opens, folder, "--panel", "DDDDDB" + letters))
    host = one("menus-host", "DB" + "." * 90 + "BB" + "." * 12 + "UB", "link.name=HOST", host=True)
    guest = one("menus-guest", "DDB" + "testaa" + "." * 40 + "B" + "." * 75 + "B", "link.name=GUEST", "link.avatar=3")
    ran = [p.reach("the song of match 1 runs") for p in (host, guest)]
    for p in (host, guest):
        p.process.kill()
        p.process.wait()
    log = host.log()
    expect(all(ran) and "Link: the song is" in log and "match 1 begins" in log and "seat 1 is a player" in log and "Pause in song" not in log,
           f"menus: a room is hosted, joined with its code typed in, a song chosen, both are ready, and the song runs: {ran}")


class Stranger:
    """A player that is not the game. Speaks the language of `relay.hpp`, or something else."""

    def __init__(self, port, code, key=None, host=False, raw=None):
        """Connects. `status` is the relay's number."""
        self.s = socket.create_connection(("127.0.0.1", port))
        self.s.settimeout(5)
        self.key = key or os.urandom(16).hex()
        self.s.sendall((raw or f"GET /v1/{code}?key={self.key}{'&host=1' if host else ''} HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                               f"Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\n\r\n").encode())
        self.got = b""
        try:
            while b"\r\n\r\n" not in self.got:
                more = self.s.recv(4096)
                if not more:
                    break
                self.got += more
        except OSError:
            pass
        head, _, self.got = self.got.partition(b"\r\n\r\n")
        self.status = int(head.split()[1]) if head else 0

    def send(self, data, kind=2, last=True):
        """Sends a message."""
        size = bytes([128 | len(data)]) if len(data) < 126 else bytes([254]) + struct.pack(">H", len(data))
        try:
            self.s.sendall(bytes([(128 if last else 0) | kind]) + size + bytes(4) + data)
            return True
        except OSError:
            return False

    def close(self):
        """Hangs up."""
        self.s.close()


def number(value):
    """A number in a message."""
    out = bytearray()
    while value > 127:
        out.append(value & 127 | 128)
        value >>= 7
    return bytes(out + bytes([value]))


class Friend(Stranger):
    """A player who follows the rules of the messages, without a game."""

    def __init__(self, port, code, name):
        """Comes in and says who he is."""
        super().__init__(port, code)
        self.heard, self.pinged, self.name = [], 0, name
        self.introduce()

    def introduce(self):
        """Says who he is, and that he is not ready. Also whenever somebody else comes, as the game does."""
        self.send(b"Ac" + number(VERSION) + number(1) + number(len(self.name)) + self.name + number(6) + number(2) + number(2))
        self.send(b"As" + b"".join(map(number, (0, 0, 0, 0, 0, 0))))

    def listen(self, seconds):
        """Collects messages: seat of the sender, letter, and the numbers behind it."""
        end, new = time.time() + seconds, []
        self.s.settimeout(.1)
        while time.time() < end:
            try:
                more = self.s.recv(65536)
                if not more:
                    break
                self.got += more
            except OSError:
                pass
            if time.time() - self.pinged > 2:
                self.pinged = time.time()
                self.send(b"ping", 1)
            while len(self.got) >= 2:
                size, head = self.got[1] & 127, 2
                if size == 126:
                    size, head = int.from_bytes(self.got[2:4], "big"), 4
                if len(self.got) < head + size:
                    break
                data, self.got = self.got[head:head + size], self.got[head + size:]
                if data[:1] == b"J":
                    self.introduce()
                if data[:1] == b"M" and len(data) > 2:
                    new.append((data[1], chr(data[2]), data[3:]))
        self.heard += new
        return new


def browse(expect):
    """Part 14."""
    songs_ = test_records.catalog()

    def one(name, wide, letters):
        """A host who uses the page while a friend talks to him. Returns the songs of the queue as the friend hears of them, his texts, the log."""
        look = next(ports)
        sets = ["picture.wide=1", "wide.width=1920", "wide.height=1080", "wide.always=1"] if wide else ["picture.wide=0", "wide.width=0", "wide.always=0"]
        host = Player(f"browse-{name}", look, 95 + wide, "link.auto=0", "link.name=HOST", *sets, host=True,
                      options=("--list", "U" * 400, "--repeat", "CSelectMusicTask+1400-1403:100000:1024", "--panel", "DDDDDB" + "DB" + "." * 60 + letters))
        port = look_up(look, "TESTAA", 150)
        host.reach("Link: connected, seat 0")
        time.sleep(1)                                                  # a host who is alone begins at "Add a song", with a friend at "Ready"
        friend = Friend(port, "TESTAA", b"ONE")
        end, said, picks = time.time() + 90, 0, 0
        while time.time() < end and "the end of it" not in " ".join(d[1:].decode("utf-8", "replace") for s, c, d in friend.heard if c == "t"):
            friend.listen(.2)
            now = host.log().count("Picked:")
            if now != picks or not said:                               # talks while the other one looks for a song
                picks, said = now, said + 1
                word = f"message {said}".encode()
                friend.send(b"At" + number(len(word)) + word)
                friend.send(b"Ae" + number(1) + number(0))
        friend.listen(1)
        host.process.kill()
        host.process.wait()
        texts = [d[1:].decode("utf-8", "replace") for s, c, d in friend.heard if c == "t"]
        queues = [numbers(d)[2::2] for s, c, d in friend.heard if c == "q"]
        first = [numbers(d)[0] - 1 for s, c, d in friend.heard if c == "g"]
        return first, queues, texts, [c for s, c, d in friend.heard if c == "e"], host.log()

    # The button stands in the middle, or in a wide window at the top of the queue, where the cursor is at first.
    find, more, begin = "B" "masaki" "DB", "B" "DB", "t" "12 hello" "M"
    for name, wide in (("alone", False), ("wide", True)):
        first, queues, texts, stickers, log = one(name, wide, find + more + begin + ("R" if wide else "") + "B" "M" + "t" " the end of it" "B")
        picked = [int(s) for s in re.findall(r"Picked: song (\d+) -1", log)]
        expect(len(picked) == 2 and picked[0] != picked[1] and all(s in songs_ for s in picked), f"browse, {name}: two songs are picked, the second one below the first in the same search: {picked}")
        expect(picked[:1] == first[-1:] and queues and queues[-1] == picked[1:], f"browse, {name}: each comes once, the first is the room's song {first[-1:]}, the other waits {queues[-1:]}")
        expect(texts == ["12 hello the end of it"] and not stickers, f"browse, {name}: the text that was begun stays, and its digits are no stickers: {texts}, {len(stickers)} stickers")
        expect("Failed" not in log and log.count("Pages were") == 0, f"browse, {name}: messages of others meanwhile do no harm")


def numbers(data):
    """All numbers in a message."""
    out, value, shift = [], 0, 0
    for b in data:
        value |= (b & 127) << shift
        shift += 7
        if b < 128:
            out.append(value)
            value = shift = 0
    return out


def talk(expect):
    """Part 12."""
    look = next(ports)
    host = Player("talk-host", look, 91, "link.players=4", "link.songs=", host=True)
    port = look_up(look, "TESTAA")
    one, two = Friend(port, "TESTAA", b"ONE"), Friend(port, "TESTAA", b"TWO")
    end = time.time() + 60
    while "seat 2 is a player" not in host.log() and time.time() < end:
        one.listen(.1), two.listen(.1)

    def told(who, wanted, wait=20.0):
        """What the host has told about the queue, as soon as `wanted` is true for it: songs and seats, and the song of the room."""
        end = time.time() + wait
        while True:
            for other in (one, two):
                other.listen(.15)
            queues, picked = ([numbers(d) for s, c, d in who.heard if c == letter and s == 0] for letter in "qg")
            now = ([tuple(queues[-1][i:i + 2]) for i in range(2, len(queues[-1]), 2)] if queues else [], picked[-1][0] - 1 if picked else None)
            if wanted(*now) or time.time() > end:
                return now

    def wish(who, what, song, at=0):
        """Asks the host to add a song (0) or to take one out (1)."""
        who.send(b"T\0w" + number(what) + number(song) + number(at))
    told(one, lambda q, s: s == -1)
    wish(one, 0, 411)
    first = told(two, lambda q, s: s == 411 and not q)
    for n, (who, song) in enumerate(((one, 889), (two, 501), (one, 761))):
        wish(who, 0, song)
        more = told(two, lambda q, s: len(q) == n + 1)  # noqa: B023
    wish(two, 1, 889, 0), wish(two, 1, 501, 0), wish(two, 1, 761, 2), wish(one, 1, 60000, 0)
    time.sleep(1)
    wish(two, 1, 501, 1)
    less = told(one, lambda q, s: len(q) == 2)
    for _ in range(30):
        wish(two, 0, 411)
    full = told(one, lambda q, s: len(q) == 20)
    more_than = told(one, lambda q, s: len(q) > 20, 2)
    expect(first == ([], 411) and more == ([(889, 1), (501, 2), (761, 1)], 411) and less[0] == [(889, 1), (761, 1)] and len(full[0]) == len(more_than[0]) == 20,
           f"talk: the first song is chosen at once {first}, others wait {more[0]}, only their own can be taken out {less[0]}, and {len(more_than[0])} fit")
    # What the players say goes to everybody. The host shows it, and nothing of it can harm him.
    for text in (b"hello", "\u3053\u3093\u306b\u3061\u306f \U0001f600".encode(), b"x" * 480, b"a\nb\x07\xe2\x80\xae", b"\xff\xff", b""):
        one.send(b"At" + number(len(text)) + text)
    for sticker, voice in ((1, 0), (88, 0), (0, 1), (0, 2), (125, 0), (99999, 0), (0, 3)):
        for _ in range(5):
            two.send(b"Ae" + number(sticker) + number(voice))
    end = time.time() + 15
    while sum(c == "t" and s == 1 for s, c, d in two.heard) < 6 and time.time() < end:
        two.listen(.2)
    texts = [d for s, c, d in two.heard if c == "t" and s == 1]
    dice = random.Random(12)
    for who in (one, two):
        for _ in range(120):
            who.send(b"A" + dice.choice([b"t", b"e", b"q", b"w", b"g", b"c", b"s"]) + bytes(dice.randrange(256) for _ in range(dice.randrange(90))))
            time.sleep(.01)
    one.listen(1)
    log = host.log()
    expect(len(texts) == 6 and host.process.poll() is None and "Stopped" not in log and "Failed" not in log and "sends too much" not in log,
           f"talk: {len(texts)} texts and 35 stickers arrive, and with 240 messages in a wrong form the host goes on")
    host.process.kill()
    host.process.wait()
    one.close(), two.close()


def strangers(expect):
    """Part 10."""
    look = next(ports)
    host = Player("strangers-host", look, 51, "link.difficulty=2", "link.players=2", host=True)
    port = look_up(look, "TESTAA")
    lost = Player("strangers-lost", look, 52, code="WRONGG")
    status = [Stranger(port, "WRONGG").status, Stranger(port, "TESTAA", host=True).status, Stranger(port, "TESTAA", raw="GET / HTTP/1.1\r\n\r\n").status,
              Stranger(port, "TESTAA", key="short").status]
    seats = [Stranger(port, "TESTAA") for _ in range(4)]
    expect(status == [404, 409, 400, 400] and [s.status for s in seats] == [101, 101, 101, 423] and look_up(look, "WRONGG", 1) is None,
           f"refused: {status} for a wrong code, a second host and nonsense, {[s.status for s in seats]} for four more players; nobody answers to a wrong code")
    old = seats[0]
    old.send(b"Ac" + number(99) + number(1) + b"what this means in version 99")
    dice = random.Random(9)
    # Lies in the form of messages: strange numbers, places far away, a play that is none.
    huge = 0xffffffff
    lies = [b"As" + b"".join(map(number, n)) for n in ((3, 99, 1, 1, 1, 0), (3, 1, huge, 1, 1, 0), (3, 1, 1, 77, 1, 0), (1,), (3, 0, 0, 2, 5, 99), (3, 0, 0, 2, 5, 1))]
    lies += [b"At" + number(huge) + b"x", b"At" + number(4) + b"\xff\xfe\xfd\xfc", b"Ae" + number(huge) + number(0), b"Ae" + number(0) + number(9), b"Aq" + number(3) + number(20), b"Aq" + number(0) + number(huge),
             b"Aw" + number(0) + number(huge) + number(0), b"Aw" + number(1) + number(411) + number(huge), b"Aw" + number(9)]
    lies += [b"Ap" + number(n) + number(at) + bytes(dice.randrange(256) for _ in range(300)) for n in (0, 1, huge) for at in (0, 5, 300000, huge)]
    lies += [b"Ag" + number(5) + number(1), b"Ab" + number(7) + number(411) + number(15), b"Ao" + number(1) + number(0), b"Ar" + number(1) + number(7) + number(huge) * 6, b"A!" + number(huge), b"A?", b"A", b"T", b"T\x09x"]
    seats[1].send(b"Ac" + number(VERSION) + number(1) + number(8) + b"\xff\x81ABCDEF" + number(huge) * 3)
    for lie in lies:
        seats[1].send(lie)
    for _ in range(150):
        seats[1].send(b"A" + bytes(dice.randrange(256) for _ in range(dice.randrange(60))))
        time.sleep(.002)
    seats[2].s.sendall(bytes(dice.randrange(256) for _ in range(3000)))
    flood = Stranger(port, "TESTAA", key=seats[1].key)                 # the same player once more: his first connection ends
    sent = 0
    while sent < 3000 and flood.send(b"Aq" + bytes(1000)):
        sent += 1
    time.sleep(1)
    again = Stranger(port, "TESTAA", key=old.key)
    code = lost.finish(90)
    expect(host.process.poll() is None and again.status == 101 and sent < 3000 and code == 0 and "no connection, reason 1" in lost.log(),
           f"lies, noise and a flood, which ends after {sent} messages: the host's game goes on, and somebody with a wrong code is told so")
    for s in (*seats, flood, again):
        s.close()
    # After all that a real friend comes. The seats of the strangers are only free after a minute, but one is.
    friend = Player("strangers-friend", look, 53, "link.difficulty=1")
    joined = friend.reach(r"Link: (connected, seat|no connection)", 60)
    ran = host.log()
    host.process.kill()
    friend.process.kill()
    expect(joined and "Failed" not in ran and "Stopped" not in ran and "with another version" in ran, "a real player is answered after that, and the other version was noticed")


def main():
    """Runs the test. Exit code 1 with a fault."""
    parts = {"plain": plain, "four": four, "lag": lag, "loss": loss, "cut": cut, "guest": guest_ends, "host": host_ends, "leave": leave, "early": early, "goes": goes, "liar": liar, "left": left_open, "menus": menus, "strangers": strangers, "internet": internet, "talk": talk, "browse": browse, "doors": doors}
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", nargs="*", choices=parts, default=list(parts))
    parser.add_argument("--exe", default=str(EXE))
    parser.add_argument("--keep", action="store_true", help="keep the folders of the players")
    a = parser.parse_args()
    clock, faults, lock = time.time(), 0, threading.Lock()
    test_link.EXE = pathlib.Path(a.exe)
    test_link.HERE = HERE
    (HERE / "exe").mkdir(parents=True)
    shutil.copy2(a.exe, HERE / "exe/gc471_pc.exe")
    shutil.copy2(ROOT / "build/Win32/soft9/Release/d3d9.dll", HERE / "exe")

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        with lock:
            print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
            faults += not true

    def part(name):
        """Runs one. An error in the test is a fault too."""
        try:
            parts[name](expect)
        except Exception as e:                                         # noqa: BLE001
            expect(False, f"{name}: {type(e).__name__}: {e}")
    # In real time, so not too many at once: each player is two programs, and those of the part "four" are four.
    if "four" in a.only:
        part("four")
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        list(pool.map(part, [n for n in a.only if n != "four"]))
    left = subprocess.run(["powershell", "-NoProfile", "-c", f"@(Get-CimInstance Win32_Process -Filter \"Name='gc471_pc.exe'\" | ? {{ $_.CommandLine -match '{HERE.name}[^0-9]' }}).Count"],
                          capture_output=True, text=True, timeout=120).stdout.strip()
    expect(left == "0", f"{left} games are left over")
    for p in Player.all:                                               # after an error in the test itself
        if p.process.poll() is None:
            p.process.kill()
    print(f"{faults} faults; {time.time() - clock:.0f}s")
    if not faults and not a.keep:
        shutil.rmtree(HERE)
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
