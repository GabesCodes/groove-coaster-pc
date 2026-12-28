"""Get updates in Play.exe, against a stand-in for GitHub on this computer.

    python decomp/tests/test_update.py [folder with Play.exe] [--github] [--only=<case>]

Every case has a small folder of its own with the real launcher in it. The game in
it is a stand-in, because only its file matters here. With --github an older
launcher updates itself from the real repository instead, which needs `gh` with a
sign-in as long as the repository is private. Works without a display.
"""
import concurrent.futures
import ctypes
import hashlib
import http.server
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import zipfile
from ctypes import wintypes

from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT  # noqa: E402
from image import ROOT  # noqa: E402

WORK = OUT / "update"
REPO = re.search(r'UpdateRepository\[\]=L"([^"]+)"', (ROOT / "port/version.hpp").read_text()).group(1)
BUILD = int(re.search(r"BuildNumber=(\d+);", (ROOT / "port/version.hpp").read_text()).group(1))
user, kernel = (ctypes.WinDLL(n, use_last_error=True) for n in ("user32", "kernel32"))
user.SetProcessDPIAware()
CALLBACK = ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)
OWN = {"controls.ini": b"mine", "control-profiles/Two sticks.ini": b"mine too", "game-data.ini": b"game471=X:\\none\n",
       "test-profile/arcade.sav": b"card", "test-profile/pc.ini": b"other.future=1\n", "HD/menus/index.tsv": b"art"}
STARTED = []                            # launchers of this run, stopped at the end if a case failed
GET, NOW = (890, 209), (847, 283)       # the buttons "Get updates" and "Check again", "Update now"


def until(what, why, seconds=20):
    """Waits until something is true."""
    end = time.time() + seconds
    while time.time() < end:
        if value := what():
            return value
        time.sleep(.03)
    raise AssertionError(why)


def windows(pid):
    """The launcher windows of a process, or of all when it is None."""
    found = []

    def each(h, _):
        """Looks at one window."""
        name, owner = ctypes.create_unicode_buffer(64), wintypes.DWORD()
        user.GetClassNameW(h, name, 64)
        user.GetWindowThreadProcessId(h, ctypes.byref(owner))
        if name.value == "GC4MAX.PC.Launcher" and pid in (None, owner.value):
            found.append((h, owner.value))
        return True
    user.EnumWindows(CALLBACK(each), 0)
    return found


def program(pid):
    """The file of a running program."""
    kernel.OpenProcess.restype = wintypes.HANDLE
    h = kernel.OpenProcess(0x1000, False, pid)
    if not h:
        return None
    name, size = ctypes.create_unicode_buffer(1000), wintypes.DWORD(1000)
    ok = kernel.QueryFullProcessImageNameW(wintypes.HANDLE(h), 0, name, ctypes.byref(size))
    kernel.CloseHandle(wintypes.HANDLE(h))
    return pathlib.Path(name.value) if ok else None


class Launcher:
    """Play.exe in a folder. It draws itself into a file, which also tells it where its buttons are."""

    def __init__(self, folder, server="", window=None, **variables):
        """Starts it, or takes over the window that an update has started."""
        self.folder, self.process = folder, None
        if window:
            self.window, self.pid = window
        else:
            self.process = subprocess.Popen([folder / "Play.exe"], cwd=folder,
                                            startupinfo=subprocess.STARTUPINFO(dwFlags=1, wShowWindow=4),
                                            env=dict(os.environ, GC4MAX_UPDATE_TEST=server, **variables))
            STARTED.append(self.process)
            self.pid = self.process.pid
            self.window = until(lambda: windows(self.pid), "no window")[0][0]
        r = wintypes.RECT()
        user.GetClientRect(self.window, ctypes.byref(r))
        self.w, self.h = r.right, r.bottom
        self.draw()

    def draw(self, name=None):
        """Has the launcher draw itself. With a name, the picture is kept."""
        file = self.folder / "launcher.png"
        user.SendMessageW(self.window, 0x8008, 0, 0)                      # WM_PICTURE
        image = Image.open(io.BytesIO(file.read_bytes())).convert("RGB")
        file.unlink()
        if name:
            image.save(WORK / (name + ".png"))
        return image

    def click(self, at):
        """Clicks at a place of the 1000 by 686 layout."""
        self.draw()
        place = round(at[0] * self.w / 1000) | round(at[1] * self.h / 686) << 16
        for message in (0x201, 0x202):
            user.SendMessageW(self.window, message, int(message == 0x201), place)
        self.draw()

    def tone(self):
        """The state that the page shows, told by the color of its text."""
        place = [round(v * self.w / 1000) for v in (60, 262, 700, 303)]
        seen = {r << 16 | g << 8 | b: n for n, (r, g, b) in self.draw().crop(place).getcolors(1 << 20)}
        for color, name in ((0x89e5bd, "good"), (0xe2b4ee, "found"), (0xffc895, "problem"), (0xf6f3fb, "plain")):
            if seen.get(color, 0) > 20:
                return name
        return None

    def wait(self, tone, seconds=20):
        """Waits for a state of the page."""
        until(lambda: self.tone() == tone, f"page never became {tone}, it is {self.tone()}", seconds)

    def close(self):
        """Closes the launcher."""
        user.PostMessageW(self.window, 0x10, 0, 0)
        until(lambda: not windows(self.pid), "launcher did not close")
        if self.process:
            assert self.process.wait(10) == 0


def package(build, files, way=zipfile.ZIP_DEFLATED):
    """A ZIP as package.py makes it."""
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", way) as z:
        for name, data in files.items():
            z.writestr(name if name.startswith("!") else f"GC-4MAX-PC-Definitive-Edition-{build}/{name}", data)
    return out.getvalue()


class GitHub(http.server.ThreadingHTTPServer):
    """Answers as GitHub does, with one release."""

    def __init__(self, build, data, **wrong):
        """Begins to answer. `wrong` changes parts of the answer."""
        self.data, self.wrong, self.asked = data, wrong, []
        name = f"GC-4MAX-PC-Definitive-Edition-{build}.zip"
        super().__init__(("127.0.0.1", 0), Answer)
        self.url = f"http://127.0.0.1:{self.server_port}"
        self.path = f"/{REPO}/releases/download/pc-{build}/{name}"
        self.release = {
            "tag_name": wrong.get("tag", f"pc-{build}"), "published_at": "2026-12-27T10:00:00Z",
            "body": "## Test \u00e4\u65e5\U0001f3b5\r\n\r\n- **One** thing with `code` and a \"quote\"\r\n- Another \\ thing\r\n",
            "author": {"login": "x", "list": [1, -2.5e3, True, None, [], {}]},
            "assets": [{"name": "other.zip", "id": 1, "size": 5}, {
                "name": name, "id": 77, "size": wrong.get("size", len(data)),
                "digest": wrong.get("digest", "sha256:" + hashlib.sha256(data).hexdigest()),
                "browser_download_url": wrong.get("address", self.url + self.path)}]}
        threading.Thread(target=self.serve_forever, daemon=True).start()

    def handle_error(self, *_):
        """A launcher that is closed in the middle ends the line, which is no news."""


class Answer(http.server.BaseHTTPRequestHandler):
    """One question of the launcher."""

    def log_message(self, *_):
        """Says nothing."""

    def do_GET(self):
        """Answers with the release or its ZIP."""
        s, wrong = self.server, self.server.wrong
        s.asked.append(self.path)
        if self.path == f"/repos/{REPO}/releases/latest":
            data = wrong.get("answer", json.dumps(s.release, ensure_ascii=wrong.get("ascii", True)).encode())
            self.send_response(wrong.get("status", 200))
        elif self.path == s.path:
            data = s.data
            self.send_response(wrong.get("file", 200))
        else:
            data = b""
            self.send_response(404)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        cut = wrong.get("cut") if self.path == s.path else None
        for i in range(0, len(data) if cut is None else cut, 1 << 16):
            self.wfile.write(data[i:i + (1 << 16)])
            time.sleep(wrong.get("slow", 0) if self.path == s.path else 0)


def tree(folder, skip=("previous-build",)):
    """All files of a folder with their content."""
    return {f.relative_to(folder).as_posix(): f.read_bytes() for f in folder.rglob("*")
            if f.is_file() and f.relative_to(folder).parts[0] not in skip}


def folder(play):
    """A folder of a player, with a build and things of the player's own."""
    place = pathlib.Path(tempfile.mkdtemp(dir=WORK, prefix="Pl\u00e4yer \u65e5 "))
    for name, data in {**OWN, "gc471_pc.exe": b"MZ old game", "README.txt": b"old"}.items():
        (place / name).parent.mkdir(parents=True, exist_ok=True)
        (place / name).write_bytes(data)
    (place / "Play.exe").write_bytes(play)
    return place


def new(play):
    """The files of a newer build. Bytes after the end of an EXE do not matter to Windows."""
    return {"Play.exe": play + b"newer", "gc471_pc.exe": b"MZ" + bytes(range(256)) * 9000 + os.urandom(200000), "README.txt": b"new",
            "controls.ini": b"template", "control-profiles/Two sticks.ini": b"template",
            "control-profiles/Another.ini": b"added", "extra/data.bin": b"", "extra/more.txt": b"abc" * 7}


def good(play, way, label):
    """A whole update, from the button to the new launcher."""
    place, files = folder(play), new(play)
    before = tree(place)
    hub = GitHub(BUILD + 1, package(BUILD + 1, files, way), ascii=way == zipfile.ZIP_STORED, slow=.02)
    app = Launcher(place, hub.url)
    assert not hub.asked, "asked before the button was pressed"
    app.click(GET)
    app.wait("found")
    app.draw("found" if way else None)
    assert len(hub.asked) == 1 and tree(place) == before, "changed something before the player said yes"
    app.click(NOW)
    app.draw("loading" if way else None)
    assert app.process.wait(30) == 0
    window = until(lambda: [w for w in windows(None) if program(w[1]) == place / "Play.exe"], "the new launcher did not start")[0]
    now = tree(place)
    want = {**before, **{k: v for k, v in files.items() if k not in OWN}}
    assert now == want, sorted(k for k in now.keys() | want.keys() if now.get(k) != want.get(k))
    old = tree(place / "previous-build", ())
    assert old == {k: before[k] for k in ("Play.exe", "gc471_pc.exe", "README.txt")}, old.keys()
    app = Launcher(place, window=window)
    app.wait("good")
    app.draw("done" if way else None)
    app.close()
    # The same once more: the folder previous-build is there already now.
    app = Launcher(place, hub.url)
    app.click(GET)
    app.wait("found")
    app.click(NOW)
    assert app.process.wait(30) == 0
    window = until(lambda: [w for w in windows(None) if program(w[1]) == place / "Play.exe"], "no second launcher")[0]
    Launcher(place, window=window).close()
    assert tree(place) == want and tree(place / "previous-build", ())["Play.exe"] == files["Play.exe"]
    hub.shutdown()
    return label


def refused(play, label, build=BUILD + 1, files=None, data=None, first="found", picture=None, **wrong):
    """Something is wrong with the release. The build has to stay exactly as it is."""
    place = folder(play)
    before = tree(place)
    data = data or package(build, files or new(play))
    hub = GitHub(build, data, **wrong)
    app = Launcher(place, hub.url)
    app.click(GET)
    app.wait(first)
    if first == "found":
        app.click(NOW)
        app.wait("problem")
    if picture:
        app.draw(picture)
    app.close()
    assert tree(place) == before, label
    assert not (place / "previous-build").exists() or not tree(place / "previous-build", ()), label
    hub.shutdown()
    return label


def running(play):
    """The game runs, or a file cannot be replaced: nothing changes, and it works afterwards."""
    place, files = folder(play), new(play)
    before = tree(place)
    hub = GitHub(BUILD + 1, package(BUILD + 1, files))
    kernel.CreateFileW.restype = wintypes.HANDLE
    for name in ("gc471_pc.exe", "README.txt"):
        # As a running program: others may read it, not write it.
        lock = kernel.CreateFileW(str(place / name), 0x80000000, 1, None, 3, 0, None)
        assert lock not in (None, 2**64 - 1)
        app = Launcher(place, hub.url)
        app.click(GET)
        app.wait("found")
        app.click(NOW)
        app.wait("problem")
        app.draw("running" if name.endswith("exe") else None)
        kernel.CloseHandle(wintypes.HANDLE(lock))
        app.close()
        assert tree(place) == before, name + " " + str([k for k, v in tree(place).items() if before.get(k) != v])
    hub.shutdown()
    return "game running and locked file"


def closed(play):
    """The launcher is closed while it downloads."""
    place = folder(play)
    before = tree(place)
    hub = GitHub(BUILD + 1, package(BUILD + 1, new(play)), slow=.5)
    app = Launcher(place, hub.url)
    app.click(GET)
    app.wait("found")
    app.click(NOW)
    time.sleep(.6)
    begin = time.time()
    app.close()
    assert time.time() - begin < 5 and tree(place) == before
    hub.shutdown()
    return "closed while downloading"


def nobody(play):
    """No network, and test addresses that are not this computer."""
    place = folder(play)
    app = Launcher(place, "http://127.0.0.1:9")
    app.click(GET)
    app.wait("problem")
    app.close()
    return "nobody answers"


def github(play):
    """A whole update from the real repository. `play` has to be a launcher with a lower number than the newest release:
    set BuildNumber lower, build the launcher, and set it back."""
    place = folder(play)
    before = tree(place)
    p = subprocess.Popen([place / "Play.exe"], cwd=place, startupinfo=subprocess.STARTUPINFO(dwFlags=1, wShowWindow=4),
                         env={k: v for k, v in os.environ.items() if k != "GC4MAX_UPDATE_TEST"})
    STARTED.append(p)
    window = until(lambda: windows(p.pid), "no window")[0][0]
    r = wintypes.RECT()
    user.GetClientRect(window, ctypes.byref(r))

    def click(at):
        """Clicks. The launcher saves no pictures here, but drawing still tells it where its buttons are."""
        user.SendMessageW(window, 0x318, 0, 4)                            # WM_PRINTCLIENT
        for message in (0x201, 0x202):
            user.SendMessageW(window, message, 0, round(at[0] * r.right / 1000) | round(at[1] * r.bottom / 686) << 16)

    begin = time.time()
    click(GET)
    # "Update now" is there as soon as GitHub has answered. Until then the click does nothing.
    until(lambda: p.poll() is not None or (time.sleep(1.5), click(NOW))[0], "the update did not end", 90)
    assert p.returncode == 0
    new_one = until(lambda: [w for w in windows(None) if program(w[1]) == place / "Play.exe"], "the new launcher did not start")[0]
    user.PostMessageW(new_one[0], 0x10, 0, 0)
    until(lambda: not windows(new_one[1]), "the new launcher did not close")
    now, old = tree(place), tree(place / "previous-build", ())
    assert all(now[k] == v for k, v in OWN.items()), "something of the player changed"
    assert old["Play.exe"] == before["Play.exe"] and now["Play.exe"] != before["Play.exe"]
    readme = now["README.txt"].decode("utf-8").splitlines()[1]
    hashes = [k + " " + hashlib.sha256(now[k]).hexdigest() for k in ("Play.exe", "gc471_pc.exe")]
    return f"updated from GitHub in {time.time() - begin:.0f} s to {readme}\n    " + "\n    ".join(hashes)


def main():
    """Runs all cases, four at a time."""
    WORK.mkdir(parents=True, exist_ok=True)
    for old in WORK.glob("Pl\u00e4yer *"):
        shutil.rmtree(old, ignore_errors=True)
    given = [a for a in sys.argv[1:] if not a.startswith("--")]
    only = next((a[7:] for a in sys.argv if a.startswith("--only=")), "")
    play = (pathlib.Path(given[0]) if given else ROOT / "build/Win32/Release").joinpath("Play.exe").read_bytes()
    if "--github" in sys.argv:
        try:
            print("ok ", github(play))
        finally:
            for p in STARTED:
                if p.poll() is None:
                    p.kill()
        return
    whole = package(BUILD + 1, new(play))
    middle = bytearray(whole)
    middle[len(middle) // 2] ^= 255
    part = {k: v for k, v in new(play).items()}
    twist = {"wrong hash": dict(digest="sha256:" + "0" * 64, picture="problem"), "no hash": dict(digest=None, first="problem"),
             "changed on the way, right hash": dict(data=bytes(middle)),
             "cut in the middle": dict(cut=len(whole) // 2), "longer than said": dict(size=len(whole) - 9),
             "download refused": dict(file=500), "a ZIP that is none": dict(data=b"MZ no zip" * 99),
             "half a ZIP": dict(data=whole[:len(whole) // 2]),
             "another address": dict(address="http://127.0.0.1:1/x.zip", first="problem"),
             "name with ..": dict(files={**part, "../evil.txt": b"x"}), "drive in a name": dict(files={**part, "C:/evil.txt": b"x"}),
             "a card inside": dict(files={**part, "test-profile/arcade.sav": b"x"}),
             "game folders inside": dict(files={**part, "Game-Data.ini": b"x"}),
             "no game inside": dict(files={"Play.exe": play}), "a text as program": dict(files={**part, "Play.exe": b"hello"}),
             "same build": dict(build=BUILD, first="good", picture="newest"), "older build": dict(build=BUILD - 1, first="good"),
             "another tag": dict(tag="v9", first="problem"), "private or no release": dict(status=404, first="problem", picture="private"),
             "too many questions": dict(status=403, first="problem"), "server down": dict(status=502, first="problem"),
             "no JSON": dict(answer=b"<html>", first="problem"), "JSON without end": dict(answer=b'{"a":[' * 60, first="problem"),
             "empty answer": dict(answer=b"", first="problem")}
    jobs = [(good, play, zipfile.ZIP_DEFLATED, "whole update, packed"), (good, play, zipfile.ZIP_STORED, "whole update, not packed"),
            (running, play), (closed, play), (nobody, play)]
    if only:
        jobs, twist = [j for j in jobs if only in (j[0].__name__, j[-1])], {k: v for k, v in twist.items() if k == only}
    faults = 0
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        started = {pool.submit(*job): str(job[0].__name__) for job in jobs}
        started |= {pool.submit(refused, play, label, **how): label for label, how in twist.items()}
        for f in concurrent.futures.as_completed(started):
            try:
                print("ok ", f.result(), flush=True)
            except Exception as e:                      # each case on its own
                faults += 1
                print("FAULT", started[f], type(e).__name__, str(e)[:300], flush=True)
    for p in STARTED:
        if p.poll() is None:
            p.kill()
    print(f"{len(started)} cases, {faults} faults")
    raise SystemExit(faults != 0)


if __name__ == "__main__":
    main()
