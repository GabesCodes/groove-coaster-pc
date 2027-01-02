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
from test_switch_pack import small_pack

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
                                        env=dict(os.environ, LOCALAPPDATA=str(folder), APPDATA=str(folder), GC4MAX_UPDATE_TEST="http://127.0.0.1:9",
                                                 GC474_DIFF_DIR=game_data()["GC474_DIFF_DIR"]))
        self.window = until(lambda: self.top("GC4MAX.PC.Launcher"), "launcher window missing")
        r = wintypes.RECT()
        user.GetClientRect(wintypes.HWND(self.window), ctypes.byref(r))
        self.w, self.h = r.right, r.bottom
        self.pads = []
        self.redraw()

    def redraw(self, keep=None):
        """Make sure all button hit boxes are current. The launcher draws itself into a file, which can be kept."""
        picture = self.folder / "launcher.png"
        user.SendMessageW(self.window, 0x8008, 0, 0)            # WM_PICTURE, only with GC4MAX_UPDATE_TEST
        if not picture.exists() and not user.IsWindow(wintypes.HWND(self.window)):
            return              # "Play" has closed the launcher
        if keep:
            shutil.copyfile(picture, keep)
        picture.unlink()

    def click(self, x, y):
        """Click at a logical coordinate and flush the repaint."""
        self.redraw()           # without a display Windows never asks for a repaint
        loc = round(x * self.w / 1000) | round(y * self.h / 686) << 16
        for message in (0x201, 0x202):
            user.SendMessageW(self.window, message, int(message == 0x201), loc)
        self.redraw()

    def pick(self, y, path):
        """Use the Windows folder dialog and wait for the launcher's validation."""
        self.redraw()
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
        kept = self.folder / "game-data.ini"                   # the dialog is gone a moment before its answer is kept
        until(lambda: kept.exists() and f"={pathlib.Path(path)}\n" in kept.read_text(encoding="utf-8"), "folder was not kept")
        self.redraw()

    def snapshot(self, name):
        """Save just this client, including when another window covers it."""
        self.redraw(WORK / (name + ".png"))

    def close(self):
        """Close a clean launcher."""
        user.PostMessageW(self.window, WM_CLOSE, 0, 0)
        assert self.process.wait(8) == 0


def keyboard(folder):
    """Bind keys: one by one, by Guided setup, refused and repeated ones, beside a controller, and what the file says then."""
    for file in (folder / "control-profiles").glob("*.ini"):
        file.unlink()
    profiles = pathlib.Path(__file__).resolve().parents[2] / "config"
    shutil.copy2(profiles / "controls-yuancon-keyboard.ini", folder / "control-profiles/YuanCon.ini")
    shutil.copy2(profiles / "controls-yuancon-keyboard.ini", folder / "controls.ini")

    def keys():
        """The keys of both boosters in controls.ini: up, down, left, right, button."""
        text = (folder / "controls.ini").read_bytes().replace(b"\0", b"").decode("latin1")
        parts = re.split(r"\[Right\]", text)
        return [[int(re.search(rf"^{n}=(\d+)", part, re.M)[1]) for n in ("UpKey", "DownKey", "LeftKey", "RightKey", "Key")] for part in parts]

    def press(vk, code, again=False):
        """Press and release a key as Windows reports it. 128 in the code marks an extended key."""
        where = (code & 127) << 16 | (code & 128) << 17 | 1
        user.SendMessageW(app.window, 0x100, vk, where | (1 << 30 if again else 0))
        user.SendMessageW(app.window, 0x101, vk, where | 3 << 30)

    app = Launcher(folder, "--controls")
    app.snapshot("keyboard")
    assert keys() == [[17, 31, 30, 32, 57], [72, 76, 75, 77, 82]]
    app.click(300, 396)                       # the left booster's hit key: a held key and a reserved one do not count
    press(0x46, 33, again=True)
    press(0x70, 59)
    app.snapshot("keyboard-reserved")
    press(0x46, 33)
    app.click(785, 423)                       # the right booster's key for up
    press(0x4F, 24)
    app.click(902, 209)
    assert keys() == [[17, 31, 30, 32, 33], [24, 76, 75, 77, 82]], keys()
    app.click(896, 252)                       # Guided setup of the right booster, Enter and an arrow among the keys
    press(0x0D, 28)
    app.snapshot("keyboard-guided")
    press(0x0D, 28)                           # the same again is not taken
    for vk, code in ((0x27, 205), (0x26, 200), (0x25, 203), (0x28, 208)):
        press(vk, code)
    app.click(902, 209)
    assert keys() == [[17, 31, 30, 32, 33], [200, 208, 203, 205, 28]], keys()
    app.click(462, 396)                       # clear the left hit key, then cancel a question with Escape
    app.click(300, 396)
    press(0x1B, 1)
    app.click(902, 209)
    assert keys() == [[17, 31, 30, 32, 0], [200, 208, 203, 205, 28]], keys()
    assert app.process.poll() is None, "Escape closed the launcher"
    user.SendMessageW(app.window, 0x100, 0x26, (200 & 127) << 16 | 1 << 24 | 1)
    time.sleep(.2)
    app.snapshot("keyboard-held")
    pad = Pad("Switch-style controller", 5, 5)
    app.pads = [pad]
    app.plug()
    user.PostMessageW(app.window, 0x219, 7, 0)
    time.sleep(1)
    app.click(411, 252)                       # Guided setup of the left booster takes a controller as before
    for held in ({"b": 5}, {"hat": 9000}):
        pad.press(*([held["b"]] if "b" in held else []), hat=held.get("hat"))
        app.plug()
        time.sleep(.3)
        press(0x47, 34)                       # and then no key
        pad.press()
        app.plug()
        time.sleep(.3)
    app.click(902, 209)
    text = (folder / "controls.ini").read_bytes().replace(b"\0", b"").decode("latin1").split("[Right]")[0]
    assert "Device=1" in text and "Button=5" in text and "POV=1" in text and "UpKey=17" in text and "\nKey=0" in text.replace("\r", ""), text
    app.close()
    print("ok  keys one by one and guided, reserved, repeated and cleared keys, and a controller by the same way")


def shortcuts(folder):
    """A controller like the YuanCon: guided setup with its last step, then shortcuts of one button and of several controls."""
    for file in (folder / "control-profiles").glob("*.ini"):
        file.unlink()
    shutil.copy2(pathlib.Path(__file__).resolve().parents[2] / "config/controls.example.ini", folder / "controls.ini")
    pad = Pad("Booster controller", 7, 7)

    def held(*buttons, **more):
        """Holds something for a moment."""
        pad.press(*buttons, **more)
        app.plug()
        time.sleep(.25)

    def saved():
        """The shortcuts in controls.ini after a click on Save."""
        app.click(886, 209)
        text = (folder / "controls.ini").read_bytes().replace(b"\0", b"").decode("latin1")
        return dict(re.findall(r"^(\w+)=(.*?)\r?$", text.split("[Shortcuts]")[1], re.M))

    def row(n):
        """The place of a line."""
        return 276 + 27 * n + 11
    app = Launcher(folder, "--controls")
    app.pads = [pad]
    app.plug()
    user.PostMessageW(app.window, 0x219, 7, 0)
    time.sleep(1)
    app.click(411, 252)                       # Guided setup of the left booster, then the middle button
    for one in ({"b": 1}, {"x1": 1000}, {"x2": -1000}):
        held(*([one["b"]] if "b" in one else []), **{k: v for k, v in one.items() if k != "b"})
        held()
    app.snapshot("shortcuts-last-step")
    held(9)
    held()
    assert saved()["Menu"] == "L.Button9"
    app.click(714, 208)                       # the view with the shortcuts
    app.click(494, row(1))
    held(1)                                   # a hit button alone is refused, then both together
    app.snapshot("shortcuts-asking")
    held()
    held(1)
    held(1, 2)
    held(2)
    held()
    app.click(494, row(3))
    held(9)
    held(9, x2=-1000)
    held()
    app.click(723, row(2))                    # none
    app.snapshot("shortcuts")
    now = saved()
    assert (now["Favorite"], now["Find"], now["Stop"]) == ("L.Hit+R.Hit", "L.Up+L.Button9", ""), now
    app.click(781, row(1))                    # the usual one again
    app.click(494, row(9))                    # both sticks up are refused, Escape ends it
    held(x2=-1000, x5=-1000)
    held()
    app.snapshot("shortcuts-refused")
    user.SendMessageW(app.window, 0x100, 0x1B, 1 << 16 | 1)
    now = saved()
    assert (now["Favorite"], now["Restart"], now["Menu"]) == ("L.Right+R.Left", "", "L.Button9"), now
    app.click(546, 208)
    app.close()
    print("ok  shortcuts: the last step of the guided setup, a combination, refused ones, none, and the usual one again")


def cards(folder):
    """The page with the IC cards: one that the game has still to make, choosing, earning songs, and what stays in the files."""
    profile = folder / "test-profile"
    ini = profile / "pc.ini"
    second = profile / "cards/1"

    def chosen():
        """The number of the chosen card."""
        return dict(line.split("=", 1) for line in ini.read_text().splitlines() if "=" in line).get("card.use")

    def own():
        """What belongs to the second card."""
        return dict(line.split("=", 1) for line in (second / "card.ini").read_text().splitlines() if "=" in line)
    profile.mkdir(exist_ok=True)
    (profile / "arcade.sav").unlink(missing_ok=True)
    ini.write_text("other.future=abc 123\n")
    app = Launcher(folder)
    app.click(640, 645)                       # the card in the footer leads to the page
    app.snapshot("cards-first-run")
    app.click(890, 218)                       # without any card there is nothing to add: the first one is still empty
    assert not (profile / "cards").exists() and chosen() == "0"
    shutil.copy2(OUT / "pc/card.sav", profile / "arcade.sav")
    first = (profile / "arcade.sav").read_bytes()
    app.click(890, 218)
    assert chosen() == "1" and own() == {"card.earn": "0"} and not (second / "arcade.sav").exists()
    app.click(890, 218)                       # that one is empty, so there is no third
    assert sorted(p.name for p in (profile / "cards").iterdir()) == ["1"]
    app.click(820, 346)                       # earn songs
    assert own() == {"card.earn": "1"}
    (second / "card.ini").write_text("card.earn=1\ncard.keys=2\ncard.open=11 149\nmissions.day=20270101\n")
    shutil.copy2(OUT / "pc/card.sav", second / "arcade.sav")
    app.click(300, 300)                       # the first one again
    assert chosen() == "0"
    app.snapshot("cards")
    app.click(600, 346)                       # everything open, and nothing that was earned is lost
    assert own() == {"card.earn": "0", "card.keys": "2", "card.open": "11 149", "missions.day": "20270101"}
    app.click(890, 218)
    assert chosen() == "2"
    app.click(941, 392)                       # an empty card goes without a question
    until(lambda: not (profile / "cards/2").exists(), "the empty card is still there")
    assert chosen() == "0" and (second / "arcade.sav").exists()
    app.click(300, 346)
    app.click(100, 218)
    app.snapshot("cards-overview")
    assert chosen() == "1" and "other.future=abc 123" in ini.read_text()
    assert (profile / "arcade.sav").read_bytes() == first
    app.close()
    (profile / "pc.ini.bak").write_text(ini.read_text())               # after a power cut: the launcher goes on from the copy, as the game does
    ini.write_bytes(b"\0" * 200)
    app = Launcher(folder)
    app.click(640, 645)
    app.click(300, 300)
    assert chosen() == "0" and "other.future=abc 123" in ini.read_text(), ini.read_text()
    app.close()
    shutil.rmtree(profile)
    print("ok  IC cards: a new one, choosing, earning songs, removing an empty one, and the first one stays as it is")


def custom_songs(folder):
    """The page of custom songs: none, one that is no song, one of a newer format, and the page scrolls."""
    own = folder / "CustomSongs"
    app = Launcher(folder)
    app.click(750, 153)
    app.snapshot("songs-none")
    assert not own.exists(), "looking at the page makes no folder"
    own.mkdir()
    (own / "no song.gcsong").write_bytes(b"no song" * 50)
    for i in range(8):
        with zipfile.ZipFile(own / f"newer {i}.gcsong", "w") as z:
            z.writestr("song.json", '{"format":99,"id":"newer-format","title":"Newer"}')
    user.SendMessageW(app.window, 6, 1, 0)    # WM_ACTIVATE: the folder is read again
    time.sleep(1)
    app.snapshot("songs-broken")
    user.SendMessageW(app.window, 0x20A, (-120 & 0xffff) << 16, 0)
    app.snapshot("songs-scrolled")
    pictures = [(WORK / f"songs-{n}.png").read_bytes() for n in ("none", "broken", "scrolled")]
    assert len(set(pictures)) == 3, "the page does not show the songs, or does not scroll"
    app.close()
    shutil.rmtree(own)
    print("ok  custom songs: none, broken ones, and scrolling")


def exercise(folder):
    """Cover settings, conflict handling, simulated input capture, profiles, and real game startup."""
    cards(folder)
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
    app.click(583, 153)
    app.click(928, 378)
    assert "link.menu=0" in ini.read_text()
    app.click(928, 378)
    assert "link.menu=1" in ini.read_text() and "discord.status" not in ini.read_text()
    app.click(928, 456)                       # covers need the status
    assert "discord.covers" not in ini.read_text()
    app.click(928, 417)
    assert "discord.status=1" in ini.read_text() and "discord.covers" not in ini.read_text()
    app.click(928, 456)
    assert "discord.covers=1" in ini.read_text()
    app.click(928, 495)
    app.click(850, 532)
    assert "practice.lead=2" in ini.read_text()
    app.snapshot("gameplay")
    assert "missions.notices=0" in ini.read_text() and "other.future=abc 123" in ini.read_text()
    assert "delay.sound=13" in ini.read_text()
    app.close()
    custom_songs(folder)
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
        keyboard(test)
        shortcuts(test)
    print("ok  integrated controls, hot plug, simulated Xbox remap, profile save and in-game isolation")
    paths = game_data()
    app = Launcher(folder)
    app.pick(399, paths["GC471_GAME_DIR"])
    app.pick(452, paths["GC474_DIFF_DIR"])
    pack = small_pack(folder / "small pack")
    app.pick(489, pack)
    app.snapshot("overview-folders")
    app.close()
    print("ok  all three native folder dialogs and persistence")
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
    assert "899 songs" in shown and "Start CSelectMusicTask" in shown and "quick start" in shown.lower()
    print("ok  Play.exe launched the PC game, 898 songs with update and one of the folder with Switch songs, Quick Start reached song select")
    app = Launcher(folder, "--fast", "--headless", "--frames", "30000", "--free", "1")
    app.click(940, 453)
    app.click(940, 489)
    assert "diff474=\n" in data.read_text() and "switch=\n" in data.read_text()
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
    """Extract the exact distribution and verify its allowlist of files before use."""
    WORK.mkdir(exist_ok=True)
    archive = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=WORK, prefix="Clean player ") as tmp:
        with zipfile.ZipFile(archive) as z:
            files = ["Play.exe", "gc471_pc.exe", "Editor.exe", "README.txt", "controls.ini",
                     *(f"control-profiles/{name}.ini" for name in ("Two sticks", "Wai Wai Party", "Keyboard", "YuanCon keyboard mode"))]
            assert sorted(z.namelist()) == sorted(archive.stem + "/" + name for name in files)
            assert z.testzip() is None
            z.extractall(tmp)
        exercise(pathlib.Path(tmp) / archive.stem)


if __name__ == "__main__":
    main()
