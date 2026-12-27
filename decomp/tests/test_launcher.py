"""Exercise the packaged launcher with a private profile. Run test_mapper.py and test_pc.py first for test fixtures."""
import ctypes
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from ctypes import wintypes

from test_mapper import App, CALLBACK, Pad, user, until, OUT
from build_tests import game_data

WORK = OUT / "launcher"
WM_CLOSE = 0x10
user.SetProcessDPIAware()


class Launcher:
    """Isolated window with optional simulated controllers."""
    top, plug = App.top, App.plug

    def __init__(self, folder, *args):
        """Start without taking foreground focus."""
        self.folder = folder
        quiet = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=4)
        self.process = subprocess.Popen([folder / "Play.exe", *args], cwd=folder, startupinfo=quiet,
                                        env=dict(os.environ, LOCALAPPDATA=str(folder), APPDATA=str(folder),
                                                 GC474_DIFF_DIR=game_data()["GC474_DIFF_DIR"]))
        self.window = until(lambda: self.top("GC4MAX.PC.Launcher"), "launcher window missing")
        r = wintypes.RECT()
        user.GetClientRect(wintypes.HWND(self.window), ctypes.byref(r))
        self.w, self.h = r.right, r.bottom
        self.pads = []
        self.redraw()

    def redraw(self):
        """Make sure all button hit boxes are current."""
        user.UpdateWindow(wintypes.HWND(self.window))
        user.SendMessageW(self.window, 0, 0, 0)

    def click(self, x, y):
        """Click at a logical coordinate and flush the repaint."""
        loc = round(x * self.w / 1000) | round(y * self.h / 686) << 16
        for message in (0x201, 0x202):
            user.SendMessageW(self.window, message, int(message == 0x201), loc)
        self.redraw()

    def pick(self, y, path):
        """Use the Windows folder dialog and wait for the launcher's validation."""
        loc = round(.42 * self.w) | round(y * self.h / 686) << 16
        user.PostMessageW(self.window, 0x201, 1, loc)
        user.PostMessageW(self.window, 0x202, 0, loc)
        dialog = until(lambda: self.top("#32770"), "folder dialog missing")

        def filename():
            """Find the shell's folder field, ignoring its separate search edit."""
            edits = []

            def child(hwnd, _):
                """Standard file name edit in a shell dialog."""
                if user.GetDlgCtrlID(wintypes.HWND(hwnd)) == 1152:
                    edits.append(hwnd)
                return True
            user.EnumChildWindows(wintypes.HWND(dialog), CALLBACK(child), 0)
            return edits[0] if edits else None

        field = until(filename, "no folder edit")
        time.sleep(.5)
        text = ctypes.create_unicode_buffer(str(pathlib.Path(path)))
        user.SendMessageW(field, 12, 0, ctypes.addressof(text))
        user.PostMessageW(user.GetDlgItem(dialog, 1), 0xf5, 0, 0)
        until(lambda: not self.top("#32770"), "folder was not accepted")
        self.redraw()

    def snapshot(self, name):
        """Save just this client, including when another window covers it."""
        from PIL import Image
        gdi = ctypes.WinDLL("gdi32")
        dc = gdi.CreateCompatibleDC(0)
        hdr = (ctypes.c_int * 10)(40, self.w, -self.h, 1 | (32 << 16))
        bits = ctypes.c_void_p()
        bmp = gdi.CreateDIBSection(dc, hdr, 0, ctypes.byref(bits), 0, 0)
        assert bmp and bits.value
        old = gdi.SelectObject(dc, bmp)
        user.PrintWindow(wintypes.HWND(self.window), wintypes.HDC(dc), 1)
        gdi.GdiFlush()
        data = ctypes.string_at(bits, self.w * self.h * 4)
        Image.frombytes("RGB", (self.w, self.h), data, "raw", "BGRX").save(WORK / (name + ".png"))
        gdi.SelectObject(dc, old)
        gdi.DeleteObject(bmp)
        gdi.DeleteDC(dc)

    def close(self):
        """Close a clean launcher."""
        user.PostMessageW(self.window, WM_CLOSE, 0, 0)
        assert self.process.wait(8) == 0


def exercise(folder):
    """Cover settings, conflict handling, simulated input capture, profiles, and real game startup."""
    ini = folder / "test-profile/pc.ini"
    data = folder / "game-data.ini"
    app = Launcher(folder)
    app.snapshot("first-run")
    assert not data.exists() and not ini.exists()
    ini.parent.mkdir(exist_ok=True)
    ini.write_text("# keep\nother.future=abc 123\nmissions.day=20261227\ndelay.sound=13\n")
    app.click(150, 270)
    assert "menu.limits=1" in ini.read_text()
    app.click(500, 270)
    assert "picture.scale=2" in ini.read_text()
    app.click(800, 270)
    assert "picture.wide=1" in ini.read_text()
    app.click(65, 641)
    assert "start.quick=1" in ini.read_text()
    app.click(296, 151)
    app.snapshot("picture")
    app.click(930, 498)
    assert "picture.waits=0" in ini.read_text()
    app.click(930, 452)
    app.click(930, 498)
    assert "picture.waits=1" in ini.read_text()
    app.click(930, 406)
    assert "picture.waits=0" in ini.read_text()
    app.click(875, 566)
    app.snapshot("artwork")
    app.click(493, 153)
    app.snapshot("audio")
    app.click(948, 310)
    app.click(433, 311)
    assert "volume.music=95" in ini.read_text()
    app.click(712, 153)
    app.click(928, 460)
    app.snapshot("gameplay")
    assert "missions.notices=0" in ini.read_text() and "other.future=abc 123" in ini.read_text()
    assert "delay.sound=13" in ini.read_text()
    app.close()
    print("ok  clean first run, presets, quick start, display dependencies, volumes, gameplay and preference preservation")
    # The test mapper uses a simulated DirectInput implementation in a separate folder, never the package.
    with tempfile.TemporaryDirectory(dir=WORK) as tmp:
        test = pathlib.Path(tmp)
        for file in ("Play.exe", "controls.ini"):
            shutil.copy2(folder / file, test)
        shutil.copy2(OUT / "fake_pads.dll", test / "dinput8.dll")
        pad = Pad("Xbox controller", 1, 1, xbox=True)
        app = Launcher(test, "--controls")
        app.pads = [pad]
        app.plug()
        user.PostMessageW(app.window, 0x219, 7, 0)
        time.sleep(1)
        app.snapshot("controls")
        app.click(320, 396)
        time.sleep(.2)
        pad.press(5)
        app.plug()
        time.sleep(.3)
        pad.press()
        app.plug()
        time.sleep(.3)
        app.click(902, 209)
        time.sleep(.2)
        assert "Button=5" in (test / "controls.ini").read_bytes().replace(b"\0", b"").decode("latin1")
        assert list((test / "control-profiles").glob("*.ini"))
        assert not (test / "test-profile/pc.ini").exists()
        app.close()
    print("ok  integrated controls, hot plug, simulated Xbox remap, profile save and in-game isolation")
    paths = game_data()
    app = Launcher(folder)
    app.pick(399, paths["GC471_GAME_DIR"])
    app.pick(452, paths["GC474_DIFF_DIR"])
    app.close()
    assert "game471=" in data.read_text(encoding="utf-8") and "diff474=" in data.read_text(encoding="utf-8")
    print("ok  both native folder dialogs and persistence")
    shutil.copy2(OUT / "pc/card.sav", ini.parent / "arcade.sav")
    app = Launcher(folder, "--fast", "--headless", "--auto", "--frames", "6000", "--list", "U" * 60)
    app.click(805, 270)
    app.snapshot("overview")
    app.click(901, 154)
    app.snapshot("devices")
    app.click(100, 153)
    app.click(860, 645)
    assert app.process.wait(10) == 0
    log = ini.parent / "arcade.log"
    until(lambda: log.exists() and "Ended" in log.read_text(errors="replace"), "game did not finish", 90)
    time.sleep(1)
    shutil.copy2(log, WORK / "quick.log")
    shown = log.read_text(errors="replace")
    assert "898 songs" in shown and "Start CSelectMusicTask" in shown and "quick start" in shown.lower()
    print("ok  Play.exe launched the PC game, 898 songs with update, Quick Start reached song select")
    app = Launcher(folder, "--fast", "--headless", "--frames", "30000", "--free", "1")
    app.click(940, 453)
    assert "diff474=\n" in data.read_text()
    app.click(145, 271)
    app.click(65, 641)
    assert "start.quick=0" in ini.read_text()
    # Start fresh. The card used with 4.74 is outside the isolated base-only profile.
    (ini.parent / "arcade.sav").rename(folder / "updated-card.sav")
    log.unlink()
    app.click(860, 645)
    assert app.process.wait(10) == 0
    until(lambda: log.exists() and "Ended" in log.read_text(errors="replace"), "base-only game did not finish", 90)
    time.sleep(1)
    shutil.copy2(log, WORK / "base.log")
    shown = log.read_text(errors="replace")
    songs = int(re.search(r"(\d+) songs can be played", shown).group(1))
    assert songs == 873 and "Failed" not in shown and shown.rstrip().endswith("Ended")
    assert all(line in shown for line in ("Start CGameMainTask", "Start CResultTask",
                                          "Free Play ends after 1 songs", "Start CGameOverTask"))
    card = (ini.parent / "arcade.sav").read_bytes()
    assert card.startswith(b"GCARC001") and card.endswith(b"GCARC001")
    print(f"ok  4.71 alone, {songs} songs, new card, whole song, results, game over and valid save")
    app = Launcher(folder, "--fast", "--headless", "--auto", "--frames", "6000", "--list", "U" * 60)
    app.click(65, 641)
    log.unlink()
    app.click(860, 645)
    assert app.process.wait(10) == 0
    until(lambda: log.exists() and "Ended" in log.read_text(errors="replace"), "card reload failed", 90)
    time.sleep(1)
    shown = log.read_text(errors="replace")
    assert "873 songs" in shown and "quick start" in shown.lower() and "Start CSelectMusicTask" in shown
    assert "damaged" not in shown.lower() and "Failed" not in shown
    print("ok  4.71-only save reopened through Quick Start")


def main():
    """Extract the exact distribution and verify its six-file allowlist before use."""
    WORK.mkdir(exist_ok=True)
    archive = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=WORK, prefix="Clean player ") as tmp:
        with zipfile.ZipFile(archive) as z:
            files = ["Play.exe", "gc471_pc.exe", "README.txt", "controls.ini",
                     "control-profiles/Two sticks.ini", "control-profiles/Wai Wai Party.ini"]
            assert sorted(z.namelist()) == sorted(archive.stem + "/" + name for name in files)
            assert z.testzip() is None
            z.extractall(tmp)
        exercise(pathlib.Path(tmp) / archive.stem)


if __name__ == "__main__":
    main()
