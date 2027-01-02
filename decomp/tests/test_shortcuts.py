"""Shortcuts of the PC edition: a button, or several controls together, open menus and mark favorites.

    python decomp/tests/test_shortcuts.py            # 1 minute, after test_pc.py, whose card it uses

First the rules in `port/shortcuts.hpp` and what the mapper makes of them, with trace_shortcuts.cpp. Then the game itself, without a
display and with a profile of its own: the hands of a player come from the setting `test.hold`. Shows:

1. A button opens the menu, and the menu opens Link Play, the finder and so on. The same button goes back.
2. Both hit buttons together mark a favorite when the player wants it so, and choose no song meanwhile. Then both sticks together do nothing.
3. A button pauses a song, and with a booster it begins again. The boosters alone never do anything in a song. What was played
   with shortcuts gives the same judge and score without them.
4. All of it from `controls.ini` with a simulated controller, in real time.
5. Without shortcuts nothing is different: the sticks together mark a favorite, as always.
"""
import concurrent.futures
import ctypes
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
from build_tests import OUT, game_data, run  # noqa: E402
from image import ROOT  # noqa: E402
from test_mapper import Pad, until  # noqa: E402

HERE, GAME = OUT / "shortcuts", ROOT / "build/Win32/Release/gc471_pc.exe"
LIST, SONG = "CSelectMusicTask", "CGameMainTask"
FIVE = "Menu=L.Button9;Favorite=L.Hit+R.Hit;Restart=L.Button9+R.Up;Find=L.Button10"


def play(name, shortcuts, hold, frames, *args):
    """A run of the game with some shortcuts, and with hands that hold something. Returns its exit code and log."""
    folder = HERE / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    shutil.copyfile(OUT / "pc/card.sav", folder / "arcade.sav")
    env = game_data() | {k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}
    line = [GAME, "--headless", "--fast", "--quick", "--auto", "--profile", folder, "--frames", frames, *args,
            "--set", f"test.shortcuts={shortcuts}", "--set", f"test.hold={hold}", "--set", "missions.notices=0",
            "--set", "link.record=1", "--set", "link.keep=1"]
    code = subprocess.run([str(x) for x in line], env=env, cwd=folder, timeout=300).returncode
    return code, (folder / "arcade.log").read_text(encoding="utf-8", errors="replace")


def tell_window(pid):
    """Tells the game's window that a device was plugged in, as Windows does it."""
    user, found = ctypes.WinDLL("user32"), []

    @ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)
    def each(window, _):
        """Notes the windows of the game."""
        owner = ctypes.c_uint32()
        user.GetWindowThreadProcessId(ctypes.c_void_p(window), ctypes.byref(owner))
        if owner.value == pid:
            found.append(window)
        return 1
    user.EnumWindows(each, None)
    for window in found:
        user.PostMessageW(ctypes.c_void_p(window), 0x219, 7, 0)


def real(late=False):
    """The game as a player has it, with `controls.ini` and a simulated controller like the YuanCon: fake_pads.cpp in the place of DirectInput.
    With `late` the controller is plugged in when the song list is there. Returns the lines of its log about shortcuts and favorites."""
    folder = HERE / "real"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W3 /LD "{ROOT}\\decomp\\tests\\fake_pads.cpp" /Fe:front_pads.dll '
              "/link dxguid.lib user32.lib gdi32.lib /EXPORT:DirectInput8Create=_DirectInput8Create@20")
    for file, name in ((GAME, GAME.name), (ROOT / "build/Win32/soft9/Release/d3d9.dll", "d3d9.dll"), (OUT / "front_pads.dll", "dinput8.dll"),
                       (OUT / "pc/card.sav", "arcade.sav")):
        shutil.copyfile(file, folder / name)
    text = (ROOT / "config/controls.example.ini").read_text()
    for name, now in (("Menu", "L.Button9"), ("Find", "L.Button9+L.Up"), ("Favorite", "L.Hit+R.Hit")):
        text = re.sub(rf"^{name}=.*$", f"{name}={now}", text, flags=re.M)
    (folder / "controls.ini").write_text(text)
    (folder / "pc.ini").write_text("start.quick=1\nmissions.notices=0\n")
    (folder / "front").write_bytes(b"")
    pad, there = Pad("Booster controller", 7, 7), not late

    def hold(*buttons, **axes):
        """What the controller reports from now on."""
        pad.press(*buttons, **axes)
        with (folder / "pads.bin").open("r+b" if (folder / "pads.bin").exists() else "wb") as f:
            f.write((struct.pack("<i", there) + pad.bytes()).ljust(4 + 10 * 352, b"\0"))
    hold()
    env = game_data() | {k: str(folder) for k in ("LOCALAPPDATA", "APPDATA", "TEMP", "TMP")}
    game = subprocess.Popen([str(folder / GAME.name), "--profile", str(folder)], cwd=folder, env=env)

    def log():
        """The log so far."""
        return (folder / "arcade.log").read_text(errors="replace") if (folder / "arcade.log").exists() else ""

    def press(told, *buttons, **axes):
        """Holds something until the log has one more line with `told`, for a second at most, and lets go."""
        before = log().count(told)
        hold(*buttons, **axes)
        end = time.monotonic() + 1
        while time.monotonic() < end and (log().count(told) == before or not told):
            time.sleep(.02)
        hold()
        time.sleep(.7)
    try:
        until(lambda: "quick start ends" in log(), "the quick start does not end", 60)
        time.sleep(3)
        if late:
            press("", 9)                                               # nobody hears that yet
            there = True
            hold()
            tell_window(game.pid)
            until(lambda: "Controllers: 1 now" in log(), "the controller is not found", 10)
        press("", 9)                                                   # it also begins the finder's shortcut, so it counts when it is let go
        press("", 9)
        press("Shortcut: Find", 9, x2=-1000)
        press("", 9)
        press("Favorite: ", 1, 2)
        press("", 1)                                                   # and one hit button still chooses a song
        time.sleep(1.5)
    finally:
        game.kill()
        game.wait()
    return re.findall(r"^\s*\d+ (Shortcut: \w+|Favorite: .*|Start CDifficultyTask)$", log(), re.M)


def main():
    """Runs all parts. Exit code 1 with a fault."""
    clock, faults = time.time(), 0

    def expect(true, what):
        """Notes a fault unless `true`."""
        nonlocal faults
        print(f"{'ok  ' if true else 'FAIL'} {what}", flush=True)
        faults += not true
    HERE.mkdir(parents=True, exist_ok=True)
    run("32", f'cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W4 /permissive- "{ROOT}\\decomp\\tests\\trace_shortcuts.cpp" /Fe:trace_shortcuts.exe '
              "/link dinput8.lib dxguid.lib ole32.lib user32.lib")
    done = subprocess.run([OUT / "trace_shortcuts.exe", HERE], capture_output=True, text=True)
    print(done.stdout, end="")
    faults += done.returncode != 0
    wait = ("--list", "." * 100)                                       # the test player leaves the song list alone
    jobs = {
        "menu": (FIVE, f"{LIST}+400-405:L.Button9;{LIST}+460-463:L.Button9;{LIST}+600-603:L.Button10;{LIST}+660-663:L.Button9", 5000, *wait),
        "favorite": (FIVE, f"{LIST}+400-420:L.Hit+R.Hit;{LIST}+600-640:L.Right+R.Left", 5000, *wait),
        "usual": ("", f"{LIST}+400-420:L.Hit;{LIST}+600-640:L.Right", 5000, "--list", "T" + "." * 100),
        "song": (FIVE, f"{SONG}+500-504:L.Button9;{SONG}+700-704:L.Button9;{SONG}+1500-1510:L.Button9+R.Up;{SONG}+2100-2130:L.Hit+R.Hit", 9000),
        "whole": (FIVE + ";LinkPlay=L.Right+R.Left", ";".join(f"{SONG}+{n}-{n + 9}:L.Button10+L.Hit" for n in range(400, 6000, 200)), 14000)}
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        ran = dict(zip(jobs, pool.map(lambda k: play(k, *jobs[k]), jobs)))
    for name, (code, log) in ran.items():
        expect(code == 0 and log.rstrip().endswith("Ended"), f"{name}: ends as it should ({code})")
    said = {k: [m for m in re.findall(r"^\s*(\d+) (Shortcut: \w+|Favorite: .*|Pause in .*|Song \d+ begins again.*|Page: .*|Start C\w+)$", log, re.M)] for k, (_, log) in ran.items()}
    for name, lines in said.items():
        print("    ", name, [" ".join(x) for x in lines if not x[1].startswith("Start")][:12])
    count = lambda name, text: sum(text in x[1] for x in said[name])  # noqa: E731
    expect(count("menu", "Shortcut: Menu") == 3 and count("menu", "Shortcut: Find") == 1, "a button opens the menu and goes back, another one opens the finder")
    expect(count("favorite", "Favorite: ") == 1 and SONG not in ran["favorite"][1], "both hit buttons mark one favorite and choose no song, and the sticks do nothing then")
    expect(count("song", "Pause in") >= 1 and count("song", "begins again") == 1, "in a song a button pauses, and with a booster it begins again")
    # What was recorded with shortcuts is played again without any: the game compares judge and score every half second.
    made = sorted((HERE / "whole/plays").glob("*.gcplay"))
    again = play("again", "", "", 20000, "--watch", made[0]) if made else (1, "")
    checks = re.search(r"Played: (\d+) checks right, (\d+) wrong", again[1])
    expect(checks and int(checks[1]) > 100 and checks[2] == "0", f"a whole song with shortcuts is the same as without: {checks[0] if checks else again[1][-300:]}")
    for late in (False, True):
        told = real(late)
        print("     ", told)
        expect(told[:5] == ["Shortcut: Menu", "Shortcut: Menu", "Shortcut: Find", "Shortcut: Menu", "Shortcut: Favorite"] and "Favorite: " in told[5]
               and told[6:] == ["Start CDifficultyTask"], f"the game reads them from controls.ini and a controller{' that is plugged in later' * late}, and one hit button still chooses a song")
    print(f"{faults} faults; {time.time() - clock:.0f}s")
    return int(bool(faults))


if __name__ == "__main__":
    sys.exit(main())
