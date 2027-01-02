"""Collect a playable build in `build/<name>`.

    python decomp/tools/package.py My-Build
    python decomp/tools/package.py --share

With --share it makes the ZIP for a release. Its name has the number of the
build from port/version.hpp, because the launcher looks for exactly that name.

Keeps an existing test-profile, game-data.ini, controls.ini and the controller
profiles, so scores and mappings survive updates.
"""
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
# The controller profiles of every build, and their files in config.
PROFILES = {"Two sticks": "controls.example.ini", "Wai Wai Party": "controls-waiwai.ini", "Keyboard": "controls-keyboard.ini",
            "YuanCon keyboard mode": "controls-yuancon-keyboard.ini"}
README = """Groove Coaster 4MAX, PC Definitive Edition
{name}, source {commit}

Extract the whole ZIP to a writable folder on Windows 10 or 11. Start Play.exe.
  1. On Overview, choose your 4.71 folder containing data.
  2. Optionally choose your 4.74 update folder containing stage and model, and
     a folder with Switch songs, if you have one.
  3. Choose a preset or adjust individual settings, then press Play.
     Your first start uses the game defaults until you choose a preset.
     Arcade uses the original picture and timers. Classic keeps portrait with PC
     conveniences. PC Enhanced uses widescreen, smooth motion and sharper graphics.
     If performance drops, reduce Sharpness under Picture or use Classic.
  4. "Get updates" on Overview fetches the newest build and installs it.
  5. Create an IC card in game before using Quick Start. With a saved card,
     Quick Start opens Free Play song select on subsequent launches.
  6. "IC card" at the bottom: choose between up to six cards, or make a new one.
     Each card has its own scores. "Earn songs" locks 49 songs as in the arcade,
     until you open them with keys: three finished songs give one. Spend them in
     the song list: Esc, Locked songs.

The launcher and game share test-profile\\pc.ini. Preferences save immediately.
Play applies controller edits and startup options. To change audio or display
timing, open Audio. F1 in game lets you measure delays while playing.
No game data or optional HD artwork is included. Use your own data folders.

Updates
  "Get updates" asks GitHub, shows what is new, and installs it when you choose
  "Update now". Your card, records, settings, controls, HD artwork and game files
  stay as they are. The build before is kept in previous-build. To go back, close
  everything and copy its files beside Play.exe.
  To update by hand, extract the new ZIP over this folder, but keep your
  controls.ini, control-profiles and test-profile.

What the PC edition adds
  - Menu: Esc on the keyboard, or Start or Back on an Xbox controller.
      In a song: continue after a count of three, restart, or go back to the song
      list. F5 restarts at once. A song you leave does not count, and you get the
      item back.
      On the screen for difficulty and items: back to the song list, if you chose
      the wrong song. Holding both sticks apart does the same. Nothing is used up.
      Elsewhere: options (F1), records (F2), missions (F4), courses (F6), find a song (F3, in
      the song list), quit.
  - Practice: a part of a song again and again. "Practice this part" in the menu of a
    running song, or "Practice" in the menu of the song list to choose a song first.
      Left and right skim through the song: a tap goes to the next beat, holding the
      stick goes on, faster and faster. The left button sets where your part begins,
      the right one where it ends (keyboard: the buttons of the two boosters). Up plays
      the song from there, down leads to "Practice this part".
      The game plays some beats by itself, then it is your turn, and at the end of the
      part it all begins again. Esc or Start leads back to the page, F5 begins the
      round again. Nothing of it counts. "Play the whole song" begins it from the
      start, and that counts as always.
  - Options (F1): timing, volumes, full screen, quick start and more. They are kept
    in test-profile\\pc.ini.
  - Link Play (beta): two to four players play the same song at the same time and see
    each other. See "Play with friends" below.
  - Picture, in the options: "Sharpness" draws tracks and scenery with 2 or 3
    times the pixels. "Smooth motion" shows as many pictures a second as your
    monitor can, such as 120 or 144, while a song is played. The game and its judging stay at 60 frames a
    second. Both are off at first. Measure the timing again after you change them.
  - Faster display and Variable refresh, in the same place: pictures go to the
    monitor without the detour over Windows' desktop, from the next start of the
    game on. Variable refresh is for G-Sync and FreeSync monitors. Both are off at
    first.
  - Sound output, in the options: "Modern" has less delay and shares the speakers
    with other programs. "Exclusive" has the least delay, but Discord, music and
    all other programs fall silent until you switch to another window. "Standard"
    is as before. Measure the timing again after a change.
  - Wide picture (Options, Picture; off at first): in full screen (F11) or a wide
    window the menus are laid out for the whole screen, and the scenery of a song
    goes on to its edges. The game's own picture stays where it is, in the same
    size. Track, notes and display are never shown beside it.
  - HD artwork (Options; Original at first): shows sharper jackets, song titles,
    navigators, avatars, menu graphics and player titles in the menus, if you have
    a pack of them. A pack is a folder named HD. Put it beside Play.exe, choose "Enhanced", or "Custom" to
    switch each kind on or off. To remove it, choose "Original" or delete the
    folder. This build has no pack. Nothing of your game files is changed, and
    songs always look like in the arcade.
  - Beside the picture, while Wide picture is off: in full screen (F11) or a wide window, the sides show the
    song with its art and levels, your best result, and the course you play or
    today's missions. They stand still during a song. Options, Picture, "Beside
    the picture" makes them black again.
  - Timing: screens and speakers at home are later than the cabinet's. "Measure"
    lets you press along with a beat, first by ear, then by eye, and sets both
    delays. At 0, as at first, the game runs exactly like the cabinet.
  - Find a song: type a part of a title or artist, or choose what to show: all songs
    or favorites, not played, not cleared, no full chain, by difficulty and level.
    The key * or both sticks together mark a favorite there too.
  - Records: what you have reached on every chart, from your card. An overview by
    difficulty, your progress by level, and a list of charts to filter and sort,
    with best score, rank, plays and the day of the score. Press the button on a
    chart for all four difficulties, and again to go to the song. Not for guests.
  - Missions: three new ones every day, chosen to suit what you play, and long
    ones over everything on your card. They earn trophies, and trophies bring the
    game's own rewards: titles, avatars, items and coins, at the start of your
    next game. A message in the menus says when one is done (it can be switched
    off in the options). Press the button on "Clear <song>" to go to that song.
  - Courses: several songs in a row with one total and a best result. Four new ones
    every day, the same for everybody (Simple, Normal, Hard and Hard Expert), two for each level, and up to twelve of your
    own with two to eight songs. Start one in the song list of Free Play. Every song
    also counts on your card as always. Clearing all songs of a ready-made course
    earns a trophy the first time. In a course a song cannot be restarted: the menu
    (Esc) begins the whole course again, or stops it.
  - Custom songs: files that end in .gcsong, made by players. In Play.exe, under
    Songs, choose "Add songs" or drop them on the window. They are checked first, and
    the page says what is wrong with one that cannot be used. In the game they have
    a folder of their own, "Custom songs", the last one under Genre, and "Find a song"
    has them under Custom. Their scores are kept in test-profile\\custom.sav. They
    unlock nothing and add nothing to your missions, trophies and coins. Not in courses,
    random songs and Link Play.
  - Discord status (off at first; in the options, or under Gameplay in Play.exe): your
    friends on Discord see which song you play, its difficulty and the time since it
    began. The game only talks to the Discord program on this computer.
  - Discord covers (off at first, under Discord status): the status also shows the
    cover of the song. Title and artist go to MusicBrainz for this, and Discord loads
    the picture from the Cover Art Archive. Not every song has one.
    Then, and while this is off, it is the Groove Coaster icon.
  - Quick start (switch it on in the options): from the start of the program
    straight to the song list of Free Play, with your card.
  - The song list opens at the song you played last.
  - Free Play: the second card on the screen "Select game mode". Any number of
    songs. To stop, hold the left stick to the left
    and the right stick to the right for a second in the song list (keyboard: A
    and the right arrow). Then come the rewards and the end of the game.
  - Favorites: push both sticks together for a moment on a song in the song list
    (keyboard: D and the left arrow). The star shows it, and the tab "Favorite"
    has all of them. The same again takes it back. Needs a card, not for guests.
  - Gone from the menus: cards, tabs, icons and texts that need the server, a
    second cabinet, a card reader or coins, and the page about the cabinet's
    headphones.
  - The menus have no countdowns. Options, "Countdowns" brings the arcade's back.
    Free Play never has them.
  - The songs themselves are the arcade's: same code, judging and score.

Make your own songs
  Start Editor.exe, or choose "Make a song" in Play.exe under Songs. Nothing of your
  game files is changed.
  1. New song: drop a music file on the window (MP3, WAV, FLAC, M4A, WMA, Opus). The
     editor finds the tempo, the first beat and the sections. Press play with the
     metronome: the clicks have to fall on the beat. If they are twice too fast or slow,
     use the two buttons under "Beats a minute". "+" beside "Music begins at" adds silence
     when a song begins too suddenly.
  2. Notes, at the left: choose a kind and click on the line at the bottom, or record
     with Space and W A S D. "Draft from the music" proposes notes, "Make the easier
     levels" makes the difficulties below. A song needs Simple, Normal and Hard.
  3. The stage: every section in the timeline has a look of its own. Choose one of 79
     scenes, or a passage out of any of 898 stages of the arcade, then its colors, its
     camera, its track and how it begins. Add any of 282 objects to it. "New stage" in the
     menu Stage proposes everything at once, and another one every time.
  4. Effects: flashes, shockwaves, text, giant objects and more, where the music hits.
  5. Checks, at the right, shows what is still missing, puts the song into your game, or
     saves a file for friends. They drop it on Play.exe.
  The picture in the middle is the game itself. The small pictures in the lists are taken
  in your game the first time that you look at them, and kept in the folder StageCache.
  An AI program that speaks MCP, such as Claude, can work in the editor with you: Help,
  "Connect an AI (MCP)". It writes notes, builds the stage and looks at it in the game.
  You see every change, Ctrl+Z takes it back, and "Let AI programs in" keeps them out.
  "Test play" (F5) starts the game with your song from where you are. Your songs are
  in the folder MySongs, those in the game in CustomSongs. Only share music that
  you may share.

Play with friends
  Everybody needs PC-26 or a newer build, and their own game data. Link Play is the
  third card on "Select game mode". From the song list, F7 opens it, or the menu (Esc).
  The host
    1. "Host over the internet". When Windows asks about the network, allow private
       and public networks. The question can be behind the game: Alt+Tab.
    2. Wait for "Your router lets friends in".
    3. "Copy the invitation" and send it only to your friends: whoever has it can
       join and can see your IP address.
  Friends copy the whole invitation, choose "Join a room" and press Ctrl+V.
  In the room
    - Add songs, then Ready. The song begins when all are ready. Everybody picks
      their own difficulty. In a match there is no pause. Esc twice leaves it.
    - T writes in the chat, Enter sends. The keys 1 to 9 send stickers. In a wide
      window chat, room and queue are side by side, otherwise they are tabs.
  If the host reads
    - "Your router does not help": forward TCP port 47147 to the host's PC in the
      router. Then type the router's internet address under "My internet address" in
      the menu Link Play, and host again.
    - "Your provider shares your internet address": let another one host.
  If a friend reads "The host cannot be reached": usually Windows' firewall on the
  host's PC. Start, "Allow an app through Windows Firewall", gc471_pc.exe, both boxes.
  "Host at home" is for one home network, with a code of six letters.
  "Match layout", in the room or the menu Link Play, divides the screen: an even split,
  yours large with the others beside it, and more, for two, three and four players.
  Too slow in a match? "Friends' view" in the menu Link Play shows points only.
  Play.exe, Gameplay, switches Link Play off. The options then have their card again.

Playing
  - Press a button at the title, then again to play with your card. To play as a
    guest, whose scores are not saved, answer "No" (stick down) and then press a
    button within ten seconds.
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
    To change the keys, open the Controls tab in Play.exe, choose "Keyboard only"
    in the list of a booster, and click a key or "Guided setup". They also work
    beside a controller.
  - Controllers: open the Controls tab in Play.exe, click "Guided setup" for each
    booster, press what it asks for, and save. The game uses it the next time it
    starts. Anything that Windows lists as a game controller works, also arcade
    sticks, and controllers that act as a keyboard.
  - Profiles keep the controls for several controllers or players. Choose one in
    Controls and save. They are files in control-profiles. These are there:
    "Two sticks" is one controller for both boosters. "Wai Wai Party" is for the
    controller of that name. "Keyboard" is the keyboard alone. "YuanCon keyboard
    mode" is for YuanCon's controller after holding its left and middle button
    for 2 seconds. If a booster does not answer there, use "Guided setup".
  - Shortcuts are for controllers with few buttons: Controls > Shortcuts. Click a
    line, press a button or hold several controls together, and let go. So the
    middle button of a YuanCon can open the menu and pause a song.
  - Controls are written to controls.ini. The keyboard always works.
  - F11 or Alt+Enter switches to full screen. Esc opens the menu, also to quit.

Game data
  game-data.ini holds the folders. Change them on Overview.
    game471   folder that contains the 4.71 "data" folder
    diff474   folder of the update from 4.71 to 4.74, with "stage" and "model"
              in it. Empty for the songs of 4.71 only
    switch    folder with the Switch songs, with "pack.ini" in it. Empty without
              them. The game and your card work without it
  Nothing in those folders is changed. No original executable is used.

Your card
  Saved in test-profile, next to this file, as arcade.sav. The game says so when
  it cannot be saved, or when a file of a song is missing or damaged.
  test-profile\\arcade.log has the details. Further cards are in test-profile\\cards,
  each in a folder of its own with its copies.

  Scores of the Switch songs are in switch.sav beside it, so the card also works
  without that folder.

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
    name, share = sys.argv[1], sys.argv[1] == "--share"
    if share:
        number = re.search(r"BuildNumber=(\d+);", (ROOT / "port/version.hpp").read_text(encoding="utf-8"))[1]
        name = "GC-4MAX-PC-Definitive-Edition-" + number
    if not name or pathlib.Path(name).name != name or name in (".", ".."):
        raise SystemExit("Choose a build name, not a path.")
    out = ROOT / "build" / name
    if share and (out.exists() or (out.parent / (name + ".zip")).exists()):
        raise SystemExit("Use a fresh name for a shareable package.")
    out.mkdir(parents=True, exist_ok=True)
    for f in ("Play.exe", "gc471_pc.exe", "Editor.exe"):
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
    for title, file in PROFILES.items():
        if not (out / "control-profiles" / f"{title}.ini").exists():
            shutil.copyfile(ROOT / "config" / file, out / "control-profiles" / f"{title}.ini")
    if not (out / "controls.ini").exists():
        shutil.copyfile(ROOT / "config/controls.example.ini", out / "controls.ini")
    ini, known = out / "game-data.ini", ROOT / "private/paths.json"
    if share:
        # Only fresh binaries, public instructions and clean templates. Never zip a played build.
        files = ["Play.exe", "gc471_pc.exe", "Editor.exe", "README.txt", "controls.ini", *(f"control-profiles/{p}.ini" for p in PROFILES)]
        archive = out.parent / (name + ".zip")
        with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED) as package:
            for item in files:
                package.write(out / item, name + "/" + item)
        print(archive, hashlib.sha256(archive.read_bytes()).hexdigest())
    elif not ini.exists() and known.exists():        # without it, Play.exe asks
        paths = json.loads(known.read_text(encoding="utf-8"))
        ini.write_text("# Folders of the game data. Nothing in them is changed.\n"
                       f"game471={paths['GC471_GAME_DIR']}\ndiff474={paths.get('GC474_DIFF_DIR', '')}\n", encoding="utf-8")
    print(out, commit)


if __name__ == "__main__":
    main()
