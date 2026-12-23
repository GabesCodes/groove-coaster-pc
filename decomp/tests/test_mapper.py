"""Controls.exe: does the game understand what it writes, and does its window do what it says?

    cmake --build --preset Win32 --target gc471_controls
    python decomp/tests/test_mapper.py      # half a minute

The first part compares port/mapper.hpp with the class of the game that reads controls.ini, port/devices.hpp. The
second opens copies of Controls.exe with simulated controllers (fake_pads.cpp), presses their buttons, and then asks
the game's class what it sees with the controls.ini that came out. Everything is in build/decomp/mapper. Pictures of
the window are saved there too. No real controller is needed, and none is tested.
"""
import concurrent.futures
import ctypes
import pathlib
import shutil
import stat
import struct
import subprocess
import sys
import time
import zlib
from ctypes import wintypes

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, run  # noqa: E402
from image import ROOT  # noqa: E402

WORK = OUT / "mapper"
STARTED = []                           # every Controls.exe of this run, so that none stays after a failure
PARTS, FILES = 8, 190                  # how many programs compare files side by side, and how many files each
user = ctypes.WinDLL("user32")
CALLBACK = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
for name, result, arguments in (
        ("SendMessageW", ctypes.c_ssize_t, (wintypes.HWND, wintypes.UINT, ctypes.c_size_t, ctypes.c_ssize_t)),
        ("PostMessageW", wintypes.BOOL, (wintypes.HWND, wintypes.UINT, ctypes.c_size_t, ctypes.c_ssize_t)),
        ("GetDlgItem", wintypes.HWND, (wintypes.HWND, ctypes.c_int)),
        ("IsWindowEnabled", wintypes.BOOL, (wintypes.HWND,)),
        ("GetWindowLongW", ctypes.c_long, (wintypes.HWND, ctypes.c_int)),
        ("GetClassNameW", ctypes.c_int, (wintypes.HWND, wintypes.LPWSTR, ctypes.c_int)),
        ("GetWindowThreadProcessId", wintypes.DWORD, (wintypes.HWND, ctypes.POINTER(wintypes.DWORD))),
        ("EnumWindows", wintypes.BOOL, (CALLBACK, wintypes.LPARAM))):
    getattr(user, name).restype, getattr(user, name).argtypes = result, arguments
WM_SETTEXT, WM_GETTEXT, WM_CLOSE, WM_COMMAND, WM_HSCROLL, WM_DEVICECHANGE = 0xC, 0xD, 0x10, 0x111, 0x114, 0x219
CB_GETCOUNT, CB_GETCURSEL, CB_GETLBTEXT, CB_SETCURSEL, CBN_SELCHANGE = 0x146, 0x147, 0x148, 0x14E, 1
TBM_SETPOS = 0x405
OK, CANCEL, YES, NO = 1, 2, 6, 7
STATUS, SAVE, PROFILE, NEW, COPY, RENAME, REMOVE, LEFT, RIGHT = 20, 21, 100, 101, 102, 103, 104, 200, 300
DEVICE, STEPS, MAP, CLEAR, TRAVEL = 0, 1, 10, 20, 30
BUTTON, ACROSS, UPRIGHT, PAD, UP, DOWN, TO_LEFT, TO_RIGHT = range(8)


def until(what, why, seconds=10):
    """Waits until what() gives something true and returns it."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if found := what():
            return found
        time.sleep(.01)
    raise AssertionError(why)


def shown(window):
    """Whether a window is not hidden. IsWindowVisible() is always false on the desktop of a service or remote shell."""
    return bool(user.GetWindowLongW(window, -16) & 0x10000000)


class Pad:
    """One simulated controller. `press` changes what it reports."""

    def __init__(self, name, number, model, xbox=False, axes=0x3F):
        """A controller at rest. `number` and `model` become its GUIDs, `axes` has one bit for each axis."""
        self.name, self.number, self.model, self.xbox, self.axes = name, number, model, xbox, axes
        self.press()

    def press(self, *buttons, hat=None, **axes):
        """Holds only these buttons, counted from 1, this direction of the pad and these axes, such as x3=1000."""
        self.buttons, self.hat, self.values = buttons, hat, [axes.get(f"x{i + 1}", 0) for i in range(8)]

    def bytes(self):
        """The controller as fake_pads.cpp reads it."""
        state = struct.pack("<8i4I", *self.values, 0xFFFFFFFF if self.hat is None else self.hat, *[0xFFFFFFFF] * 3)
        state += bytes(128 if i + 1 in self.buttons else 0 for i in range(128))
        return self.name.encode("utf-16-le").ljust(64, b"\0") + struct.pack("<4i", self.number, self.model, self.xbox, self.axes) \
            + state.ljust(272, b"\0")


class App:
    """A running copy of Controls.exe in a folder of its own."""

    def __init__(self, name, pads, ini=None):
        """Makes the folder and starts the program. `ini` is the text of controls.ini, None for no file."""
        self.folder, self.pads, self.process = WORK / name, pads, None
        self.folder.mkdir(parents=True)
        shutil.copy2(ROOT / "build/Win32/Release/Controls.exe", self.folder)
        shutil.copy2(OUT / "fake_pads.dll", self.folder / "dinput8.dll")
        shutil.copy2(OUT / "trace_mapper.exe", self.folder)
        (self.folder / "gc471_arcade.exe").write_bytes(b"")        # it only looks whether there is one
        self.ini = self.folder / "controls.ini"
        if ini is not None:
            self.ini.write_text(ini)
        self.start()

    def start(self):
        """Starts the program and waits for its window."""
        self.plug()
        # 4 shows it without taking the focus from anybody.
        quiet = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=4)
        self.process = subprocess.Popen([self.folder / "Controls.exe"], cwd=self.folder, startupinfo=quiet)
        STARTED.append(self.process)
        self.window = until(lambda: self.top("GrooveCoasterControls"), "no window")
        until(lambda: self.text(STATUS), "the window is empty")

    def top(self, kind):
        """The program's visible window of a class, None if there is none."""
        found = []

        def look(window, _):
            """Called for each window."""
            pid, name = wintypes.DWORD(), ctypes.create_unicode_buffer(64)
            user.GetWindowThreadProcessId(window, pid)
            user.GetClassNameW(window, name, 64)
            if pid.value == self.process.pid and name.value == kind and shown(window):
                found.append(window)
            return True
        user.EnumWindows(CALLBACK(look), 0)
        return found[0] if found else None

    def plug(self):
        """Writes the controllers and what they report."""
        data = struct.pack("<i", len(self.pads)) + b"".join(p.bytes() for p in self.pads)
        with (self.folder / "pads.bin").open("r+b" if (self.folder / "pads.bin").exists() else "wb") as f:
            f.write(data.ljust(4 + 10 * 352, b"\0"))

    def text(self, control, window=None):
        """The text of a control."""
        out = ctypes.create_unicode_buffer(512)
        user.SendMessageW(user.GetDlgItem(window or self.window, control), WM_GETTEXT, 512, ctypes.addressof(out))
        return out.value

    def click(self, control):
        """Clicks a button that can be clicked."""
        button = user.GetDlgItem(self.window, control)
        assert user.IsWindowEnabled(button) and shown(button), f"button {control} is off"
        user.PostMessageW(self.window, WM_COMMAND, control, 0)

    def rows(self, control):
        """The rows of a list, and which one is selected."""
        box, out = user.GetDlgItem(self.window, control), []
        for i in range(user.SendMessageW(box, CB_GETCOUNT, 0, 0)):
            row = ctypes.create_unicode_buffer(300)
            user.SendMessageW(box, CB_GETLBTEXT, i, ctypes.addressof(row))
            out.append(row.value)
        return out, user.SendMessageW(box, CB_GETCURSEL, 0, 0)

    def choose(self, control, row):
        """Selects a row of a list, given by its beginning."""
        names, _ = self.rows(control)
        user.SendMessageW(user.GetDlgItem(self.window, control), CB_SETCURSEL,
                          next(i for i, n in enumerate(names) if n.startswith(row)), 0)
        user.PostMessageW(self.window, WM_COMMAND, control | CBN_SELCHANGE << 16, 0)

    def answer(self, button, name=None):
        """Answers a question. `name` goes into its field."""
        box = until(lambda: self.top("#32770"), "no question")
        if name is not None:
            field = until(lambda: user.GetDlgItem(box, 10), "no field")
            typed = ctypes.create_unicode_buffer(name)
            user.SendMessageW(field, WM_SETTEXT, 0, ctypes.addressof(typed))
        user.PostMessageW(box, WM_COMMAND, button, 0)
        return box

    def gone(self):
        """Waits until no question is open."""
        until(lambda: not self.top("#32770"), "the question stays open")

    def says(self, *words):
        """Waits until the text at the bottom has all these words."""
        try:
            until(lambda: all(w in self.text(STATUS) for w in words), "")
        except AssertionError:
            raise AssertionError(f"expected {words}, the window says: {self.text(STATUS)!r}") from None

    def hold(self, pad, *buttons, **more):
        """Presses something on a controller."""
        pad.press(*buttons, **more)
        self.plug()

    def give(self, pad, before, after, *buttons, **more):
        """Waits for a question with the words `before`, presses the answer, waits for `after` and lets go."""
        self.says(before)
        self.hold(pad, *buttons, **more)
        self.says(after)
        self.hold(pad)

    def save(self):
        """Saves and waits until it is done."""
        self.click(SAVE)
        self.says("Saved.")

    def game(self, pad=None, *buttons, **more):
        """What the game sees with the present controls.ini while something is pressed: ten bits."""
        if pad:
            self.hold(pad, *buttons, **more)
        bits = int(subprocess.run([self.folder / "trace_mapper.exe", "game"], capture_output=True, text=True, check=True).stdout)
        if pad:
            self.hold(pad)
        return bits

    def close(self, answer=None):
        """Closes the window. `answer` is for the question whether to save, None if none may come."""
        user.PostMessageW(self.window, WM_CLOSE, 0, 0)
        if answer:
            self.answer(answer)
        assert self.process.wait(10) == 0, "Controls.exe ended with an error"

    def picture(self, name):
        """Saves a picture of the window as PNG in the folder of the test."""
        made = self.folder / "picture.bin"
        (self.folder / "picture").mkdir()                          # fake_pads.cpp looks for it
        until(made.exists, "no picture")
        data = made.read_bytes()
        made.unlink()
        w, h = struct.unpack_from("<2i", data)
        rows = bytearray()
        for y in range(h):
            line = data[8 + y * w * 4:8 + (y + 1) * w * 4]
            rgb = bytearray(w * 3)
            rgb[0::3], rgb[1::3], rgb[2::3] = line[2::4], line[1::4], line[0::4]
            rows += b"\0" + rgb

        def chunk(kind, body):
            """One part of a PNG file."""
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
        (WORK / f"{name}.png").write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                                           + chunk(b"IDAT", zlib.compress(bytes(rows))) + chunk(b"IEND", b""))


def old_file():
    """An own controls.ini from before this program: opening changes nothing, setting up step by step changes what the
    game sees, comments stay, and the old controls are kept as a profile."""
    pad = Pad("Xbox controller", 1, 1, xbox=True, axes=0x1F)
    before = (ROOT / "config/controls-waiwai.ini").read_text()
    app = App("old-file", [pad], before)
    app.says("Not saved yet")
    assert app.text(LEFT + MAP + BUTTON) == "Left trigger" and app.text(RIGHT + MAP + BUTTON) == "Right trigger"
    assert app.game(pad, 101) == 16 and app.game(pad, 102) == 512
    app.picture("old-file")
    app.close()
    assert app.ini.read_text() == before and not (app.folder / "control-profiles").exists(), "opening changed a file"
    known = app.folder / "control-profiles"
    known.mkdir()
    (known / "Wai Wai.ini").write_text(before)                     # as package.py puts it there
    app.start()
    app.says("Saved.")
    assert app.rows(PROFILE) == (["Wai Wai"], 0)
    app.close()
    shutil.rmtree(known)
    app.start()
    app.click(LEFT + STEPS)
    app.give(pad, "LEFT booster: press the button", "let go", 5)
    app.says("push the stick to the RIGHT")
    app.picture("steps")
    app.give(pad, "push the stick to the RIGHT", "let go", x4=900)
    app.give(pad, "push it UP", "Not saved", x5=-900)
    app.click(RIGHT + STEPS)
    app.give(pad, "RIGHT booster: press the button", "let go", 102)
    app.give(pad, "RIGHT, or", "Not saved", hat=9000)
    assert app.ini.read_text() == before, "it saved without being asked"
    app.save()
    seen = [app.game(pad, **{"x4": 900}), app.game(pad, x4=-900), app.game(pad, x5=-900), app.game(pad, x5=900), app.game(pad, 5),
            app.game(pad, 102), app.game(pad, hat=0), app.game(pad, hat=27000), app.game(pad, 101), app.game(pad, x1=900)]
    assert seen == [8, 4, 1, 2, 16, 512, 32, 128, 0, 0], seen
    text = app.ini.read_text()
    assert all(line in text for line in before.splitlines() if line.startswith(";")), "a comment was lost"
    assert app.rows(PROFILE)[0] == ["My controls", "Old controls"], app.rows(PROFILE)
    app.choose(PROFILE, "Old controls")
    app.says("Not saved yet")
    app.save()
    assert app.game(pad, 101) == 16 and app.game(pad, 5) == 0
    app.close()


def profiles():
    """New, copied, renamed and deleted profiles, and the questions about changes."""
    pad = Pad("Arcade stick", 1, 1, axes=3)
    app = App("profiles", [pad])
    folder = app.folder / "control-profiles"
    app.says("Not saved yet")
    app.save()
    assert app.game(pad, 1) == 16 and app.game(pad, 2) == 512
    app.click(COPY)
    box = app.answer(OK, "My controls")                            # taken
    until(lambda: "already" in app.text(11, box), "a taken name was accepted")
    app.answer(OK, "a/b")
    until(lambda: "Not allowed" in app.text(11, box), "a bad name was accepted")
    app.answer(OK, "  \u30b0\u30eb\u30fc\u30f4 2 ")
    app.gone()
    app.click(LEFT + MAP + BUTTON)
    app.give(pad, "press the button", "Not saved", 7)
    app.save()
    assert (folder / "\u30b0\u30eb\u30fc\u30f4 2.ini").exists() and app.game(pad, 7) == 16 and app.game(pad, 1) == 0
    app.choose(PROFILE, "My controls")
    app.says("Not saved yet")
    app.save()
    assert app.game(pad, 7) == 0 and app.game(pad, 1) == 16
    app.click(LEFT + CLEAR + BUTTON)
    until(lambda: app.text(LEFT + MAP + BUTTON) == "None", "not cleared")
    app.choose(PROFILE, "\u30b0")                                  # with a change: go back, then forget it
    app.answer(CANCEL)
    app.gone()
    until(lambda: app.rows(PROFILE)[1] == 0, "the list does not go back")
    app.choose(PROFILE, "\u30b0")
    app.answer(NO)
    app.gone()
    until(lambda: app.text(LEFT + MAP + BUTTON) == "Button 7", "the other profile is not shown")
    app.save()
    app.click(RENAME)
    app.answer(OK, "Stick")
    app.gone()
    app.says("Saved.")
    assert sorted(p.name for p in folder.iterdir()) == ["My controls.ini", "Stick.ini"], list(folder.iterdir())
    assert app.game(pad, 7) == 16
    app.click(REMOVE)
    app.answer(YES)
    app.gone()
    until(lambda: app.rows(PROFILE)[0] == ["My controls"], "not deleted")
    assert app.text(LEFT + MAP + BUTTON) == "Button 1", "the cleared button was saved"
    assert app.game(pad, 7) == 16, "deleting changed the game's controls"
    app.click(NEW)
    app.answer(OK, "Third")
    app.gone()
    app.close(YES)                                                 # saves at the end
    assert (folder / "Third.ini").exists() and app.game(pad, 1) == 16
    app.start()
    app.says("Saved.")
    assert app.rows(PROFILE) == (["My controls", "Third"], 1)
    app.close()


def single():
    """Each single control, buttons as directions, the slider, canceling, and warnings."""
    pad = Pad("Pad", 1, 1, axes=0xFF)
    other = Pad("Other", 2, 2)
    app = App("single", [pad, other])
    app.choose(RIGHT + DEVICE, "1")
    until(lambda: "twice" in app.text(STATUS), "no warning about a button for two things")
    for control, press in ((PAD, {"hat": 18000}), (ACROSS, {"x7": -1000}), (UPRIGHT, {"x3": 1000})):
        app.click(RIGHT + MAP + control)
        app.give(pad, "RIGHT booster", "is used twice", **press)
    for control, button in ((BUTTON, 128), (UP, 11), (DOWN, 12), (TO_LEFT, 13), (TO_RIGHT, 14)):
        app.click(RIGHT + MAP + control)
        app.says("RIGHT booster")
        app.hold(other, 3)
        app.says("another controller")
        app.hold(other)
        app.hold(pad, button)
        app.says("same direction pad")
        app.hold(pad)
    app.click(RIGHT + CLEAR + PAD)
    app.click(RIGHT + MAP + BUTTON)
    app.says("RIGHT booster")
    app.click(CANCEL)
    app.says("Not saved")
    assert app.text(RIGHT + MAP + BUTTON) == "Button 128"
    slider = user.GetDlgItem(app.window, RIGHT + TRAVEL)
    user.SendMessageW(slider, TBM_SETPOS, 1, 800)
    user.PostMessageW(app.window, WM_HSCROLL, 0, slider)
    until(lambda: app.text(RIGHT + TRAVEL + 1) == "80 %", "the slider does nothing")
    app.picture("single")
    app.save()
    seen = [app.game(pad, *b) >> 5 for b in ((128,), (11,), (12,), (13,), (14,))]
    assert seen == [16, 1, 2, 4, 8], seen
    seen = [app.game(pad, **a) >> 5 for a in ({"x7": -900}, {"x7": -700}, {"x7": 900}, {"x3": 900}, {"x3": -900})]
    assert seen == [8, 0, 4, 1, 2], seen
    app.hold(pad, 1, 11, x1=1000)
    time.sleep(.2)
    app.picture("pressed")
    app.close()


def plugging():
    """No controller, then two of them in another order: the boosters keep theirs. Eight is the most."""
    left, right = Pad("Left pad", 1, 1), Pad("Right pad", 2, 1)
    app = App("plugging", [])
    app.says("No controller found")
    app.click(LEFT + STEPS)
    app.says("Plug in a controller first")
    app.pads = [left, right]
    app.plug()
    user.PostMessageW(app.window, WM_DEVICECHANGE, 7, 0)
    until(lambda: len(app.rows(LEFT + DEVICE)[0]) == 3, "the controllers do not appear")
    app.choose(RIGHT + DEVICE, "2")
    app.save()
    assert app.game(left, x1=900) == 8 and app.game(right, 2) == 512
    app.pads = [right, left]
    app.plug()
    assert app.game(right, 2) != 512, "the numbers of the controllers have not changed"
    user.PostMessageW(app.window, WM_DEVICECHANGE, 7, 0)
    app.says("other numbers")
    app.save()
    assert app.game(left, x1=900) == 8 and app.game(right, 2) == 512
    app.pads = [left, right]
    app.plug()
    user.PostMessageW(app.window, WM_DEVICECHANGE, 7, 0)
    app.says("other numbers")
    app.save()
    app.pads = [left]
    app.plug()
    user.PostMessageW(app.window, WM_DEVICECHANGE, 7, 0)
    until(lambda: "2: Right pad (not connected)" in app.rows(RIGHT + DEVICE)[0], "not noticed")
    assert app.rows(LEFT + DEVICE) == (["None, only the keyboard", "1: Left pad"], 1) and app.rows(RIGHT + DEVICE)[1] == 2
    app.picture("unplugged")
    app.pads = [Pad(f"Pad {i}", 10 + i, 10 + i) for i in range(10)]
    app.plug()
    user.PostMessageW(app.window, WM_DEVICECHANGE, 7, 0)
    until(lambda: sum("Pad " in r for r in app.rows(LEFT + DEVICE)[0]) == 8, "not eight controllers")
    app.close()


def read_only():
    """A controls.ini that cannot be written: the player is told, the file stays, nothing is left behind."""
    pad = Pad("Pad", 1, 1)
    before = (ROOT / "config/controls.example.ini").read_text()
    app = App("read-only", [pad], before)
    app.ini.chmod(stat.S_IREAD)
    app.click(LEFT + CLEAR + BUTTON)
    until(lambda: app.text(LEFT + MAP + BUTTON) == "None", "not cleared")
    app.click(SAVE)
    app.answer(CANCEL)                                             # a box with only OK closes with either
    app.gone()
    app.says("Not saved")
    assert app.ini.read_text() == before and not (app.folder / "controls.ini.new").exists()
    app.ini.chmod(stat.S_IWRITE)
    app.save()
    assert app.game(pad, 1) == 0 and app.game(pad, 2) == 512
    app.close()


def compare(part):
    """One of the programs that compare files, or the one for the steps when `part` is -1. Returns its text."""
    folder = WORK / f"compare{part}"
    folder.mkdir()
    shutil.copy2(OUT / "trace_mapper.exe", folder)
    line = ["steps"] if part < 0 else ["files", str(471 + part), str(FILES)]
    done = subprocess.run([folder / "trace_mapper.exe", *line], capture_output=True, text=True, timeout=300)
    assert done.returncode == 0, done.stdout
    return done.stdout.splitlines()[0]


def main():
    """Runs all parts side by side. Returns 1 when one fails, else 0."""
    tests = ROOT / "decomp/tests"
    if WORK.exists():
        for file in WORK.rglob("*.ini"):
            file.chmod(stat.S_IWRITE)
        shutil.rmtree(WORK)
    WORK.mkdir(parents=True)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(14) as pool:
        flags = "cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W3"
        for built in [pool.submit(run, "32", f'{flags} "{tests}\\trace_mapper.cpp" /Fe:trace_mapper.exe '
                                             "/link dinput8.lib dxguid.lib ole32.lib user32.lib"),
                      pool.submit(run, "32", f'{flags} /LD "{tests}\\fake_pads.cpp" /Fe:fake_pads.dll '
                                             "/link dxguid.lib user32.lib gdi32.lib /EXPORT:DirectInput8Create=_DirectInput8Create@20")]:
            built.result()
        jobs = {pool.submit(f): f.__doc__.split(":")[0].split(".")[0] for f in (old_file, profiles, single, plugging, read_only)}
        jobs |= {pool.submit(compare, part): None for part in range(-1, PARTS)}
        for job in concurrent.futures.as_completed(jobs):
            try:
                print("ok     ", job.result() or jobs[job], flush=True)
            except Exception as error:
                failed += 1
                print("FAILED ", jobs[job] or "comparison", "-", type(error).__name__, error, "at line", error.__traceback__.tb_next.tb_lineno)
    for process in STARTED:
        if process.poll() is None:
            process.kill()
    print(f"{len(jobs)} parts, {failed} failed")
    return int(bool(failed))


if __name__ == "__main__":
    raise SystemExit(main())
