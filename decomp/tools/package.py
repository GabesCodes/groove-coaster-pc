"""Collect a playable build in `build/<name>`.

    python decomp/tools/package.py My-Build

Keeps an existing test-profile, game-data.ini, controls.ini and the profiles of
Controls.exe, so scores and mappings survive updates.
"""
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
README = """Groove Coaster 4MAX, PC edition
{name}, source {commit}

Start Play.exe.

What the PC edition adds
  - Free Play: the lowest card on the screen "Select game mode". Any number of
    songs and no countdowns in its menus. To stop, hold the left stick to the left
    and the right stick to the right for a second in the song list (keyboard: A
    and the right arrow). Then come the rewards and the end of the game.
  - Favorites: push both sticks together for a moment on a song in the song list
    (keyboard: D and the left arrow). The star shows it, and the tab "Favorite"
    has all of them. The same again takes it back. Needs a card, not for guests.
  - The songs themselves are the arcade's: same code, timing, judging, score.

Playing
  - Press a button at the title. Then wait about two seconds: your card is read
    by itself. Pressing a button at the card screen plays as a guest instead.
  - A new card asks for a name first. Move with the stick, choose Confirm at the
    end, then Yes. A card that already has a save keeps its name.
  - The first game of a new card starts with a welcome and 20,000 coins.
  - Left alone, the title shows the logos, news and a song that plays itself.
  - One credit is always there. A game is three songs. On a cabinet the operator
    chooses this, a new one is set to two.
  - Every chart you clear counts as one trophy. That is our offline rule: on the
    cabinet a server counted them. From 10 trophies on, the rewards for them
    appear at the start of a game.
  - Shop, events, rankings and network screens are left out.

Controls
  - Left booster: W, A, S, D and Space. Right booster: arrow keys and right Ctrl.
  - Controllers: start Controls.exe, click "Set up step by step" for each
    booster, press what it asks for, and save. The game uses it the next time it
    starts. Anything that Windows lists as a game controller works, also arcade
    sticks. The keys of the keyboard are fixed.
  - Profiles keep the controls for several controllers or players. Choose one in
    Controls.exe and save. They are files in control-profiles. Two are there:
    "Two sticks" is one controller for both boosters, "Wai Wai Party" is for the
    controller of that name.
  - Controls.exe only changes controls.ini, which can also be edited by hand.
  - F11 or Alt+Enter switches to full screen, Esc quits.

Game data
  game-data.ini holds the folders. Delete it to be asked again.
    game471   folder that contains the 4.71 "data" folder
    diff474   folder of the update from 4.71 to 4.74, with "stage" and "model"
              in it. Empty for the songs of 4.71 only
  Nothing in those folders is changed. No original executable is used.

Your card
  Saved in test-profile, next to this file, as arcade.sav. The game says so when
  it cannot be saved, or when a file of a song is missing or damaged.
  test-profile\\arcade.log has the details.

  Whenever the card has changed since the last start, the game puts a copy into
  test-profile\\card-copies and keeps the newest ones. If the card is ever
  damaged, the newest copy takes its place by itself. To go back by hand: close
  the game, copy a file from there and name it arcade.sav.

If the game crashes
  It leaves a folder test-profile\\crash-<time>. Send that whole folder. It
  contains the log and a part of the game's memory, with the name on your card.
"""


def main():
    """Copies the programs and writes the texts and settings beside them.
    The name of the build is the first argument."""
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    name = sys.argv[1]
    out = ROOT / "build" / name
    out.mkdir(parents=True, exist_ok=True)
    for f in ("Play.exe", "Controls.exe", "gc471_pc.exe"):
        shutil.copy2(ROOT / "build/Win32/Release" / f, out / f)
        print(f, hashlib.sha256((out / f).read_bytes()).hexdigest())
    # Names of the functions for this very program, to read a crash.dmp. Not for the player.
    symbols = ROOT / "build/symbols" / name
    symbols.mkdir(parents=True, exist_ok=True)
    shutil.copy2(ROOT / "build/Win32/Release/gc471_pc.pdb", symbols)
    shutil.copy2(ROOT / "build/Win32/Release/gc471_pc.exe", symbols)
    head = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, text=True, capture_output=True)
    commit = "commit " + head.stdout.strip() if head.returncode == 0 else "built outside of Git"
    if head.returncode == 0 and subprocess.check_output(["git", "status", "--porcelain"], cwd=ROOT, text=True).strip():
        commit += " plus uncommitted changes"
    (out / "README.txt").write_text(README.format(name=name, commit=commit), encoding="utf-8", newline="\r\n")
    (out / "control-profiles").mkdir(exist_ok=True)
    for title, file in (("Two sticks", "controls.example.ini"), ("Wai Wai Party", "controls-waiwai.ini")):
        if not (out / "control-profiles" / f"{title}.ini").exists():
            shutil.copyfile(ROOT / "config" / file, out / "control-profiles" / f"{title}.ini")
    if not (out / "controls.ini").exists():
        shutil.copyfile(ROOT / "config/controls.example.ini", out / "controls.ini")
    ini, known = out / "game-data.ini", ROOT / "private/paths.json"
    if not ini.exists() and known.exists():        # without it, Play.exe asks
        paths = json.loads(known.read_text(encoding="utf-8"))
        ini.write_text("# Folders of the game data. Nothing in them is changed.\n"
                       f"game471={paths['GC471_GAME_DIR']}\ndiff474={paths.get('GC474_DIFF_DIR', '')}\n", encoding="utf-8")
    print(out, commit)


if __name__ == "__main__":
    main()
