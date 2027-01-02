# Groove Coaster 4MAX: PC Definitive Edition

**English** | [日本語](README.ja.md)

![Groove Coaster 4MAX, PC Definitive Edition](port/launcher/banner.png)

[**Download for Windows**](https://github.com/GabesCodes/groove-coaster-pc/releases/latest) · [Setup](#setup) · [Controls](#controls) · [Practice](#practice) · [Play with friends](#play-with-friends) · [What's new](CHANGELOG.md)

**Groove Coaster 4MAX Diamond Galaxy on Windows 10 and 11.** Play in portrait or see the stage extend across an ultrawide screen. Search by title or artist, loop a tricky passage in Practice, or build a song queue with up to three friends in Link Play.

**Bring your own arcade data.** The download contains no game files. Version 4.71 gives you 873 songs. Adding the optional 4.74 update brings the total to 898.

![Song select with the selected jacket and song list arranged side by side](docs/images/wide-select.webp)

## Arcade accuracy

The PC edition builds on the [arcade decompilation](https://github.com/GabesCodes/groove-coaster-decomp). **Charts, timing, judgments, scoring, gauge, camera, effects and sound follow the arcade game.**

- The [PC tests](decomp/tests/test_pc.py) compare the compiled song code with the arcade build, function by function.
- The [full-song tests](decomp/tests/test_whole.py) replay the same inputs against the original judgment and scoring code. All 309,629 frames matched, including runs with repeated pauses.
- Judging stays at 60 Hz. Timing offsets and display enhancements are opt-in.

## What the PC edition adds

### Picture

![A song whose scenery goes on across a wide screen](docs/images/wide-song.webp)

- **Wide picture** lays out menus for 16:9 and 21:9. During play, the scenery extends to the edges, even at 32:9. The track and notes stay in place.
- **Sharpness** renders the track and scenery at 2× or 3× resolution.
- **Smooth motion** follows your display's refresh rate, tested from 60 to 240 Hz. The game still judges inputs at 60 Hz.
- For G-Sync or FreeSync, turn **Faster display** on and **Smooth motion** off to unlock **Variable refresh**.
- Turn off **Wide picture** to use **Song and records on sides**. Your best result and today’s missions appear beside the portrait playfield.

![The clock face in Night of Nights spans a 32:9 screen](docs/images/night-32x9.webp)

### Practice

![Bonetrousle on Hard. Skimming through the chart, marking a three-second loop and playing round three](docs/images/practice-loop.webp)

**Stuck on a few seconds of a song?** Pause and choose **Practice this part** to start where you are, or open **Practice** from the song list.

1. Move the stick left or right to skim through the chart. Push up to listen as you go. Taller bars mark busier passages.
2. Press the left button to mark the start and the right button to mark the end. Choose a lead-in of 2, 4, 8 or 16 beats and select **Practice this part**.
3. Compare your hits with your last and best rounds as the section loops. Press `F5` to retry immediately or `Esc` to adjust the loop.

The game remembers the loop for each chart. Practice leaves scores, missions and trophies untouched. Choose **Play the whole song** for a scored run.

### Optional HD artwork

![The same jacket in song select with the original artwork on the left and HD artwork on the right](docs/images/jacket-comparison.webp)

*Song select at the same scale. Original on the left, HD pack on the right.*

With a separate pack in the `HD` folder, open **Picture → Artwork settings** in the launcher. Choose **Enhanced** to use everything installed, or **Custom** to pick song jackets, lettering, navigators, avatar icons, menu graphics and player titles individually. **Original** switches back to the arcade artwork. The download includes no HD pack.

For the preview pack, we looked for higher-resolution originals first. On covers that needed different treatment for text and illustration, we isolated the lettering, upscaled the two layers separately and combined them again. That keeps small strokes legible without sharpening the entire illustration.

### Link Play (beta)

![A Link Play room in a wide window: chat and stickers, the players and the song, and the queue](docs/images/link-room.webp)

**Play live with two to four people** over the internet or on a local network. One player hosts the room in-game. Everyone can join without an account or a dedicated server.

![Four players in one match, each with a playfield of their own](docs/images/link-match.webp)

![Two layouts of a match: an even split for two, and the own picture large with three friends beside it](docs/images/link-layouts.webp)

- **Your own song never waits for the network.** It plays exactly as it does alone. A friend's play is shown a moment later instead.
- **Everybody chooses their own difficulty.**
- **Layouts:** a true 50/50 for two, yours large with the others beside it for three or four, and more. Each number of players has its own, and you choose your side.
- **Queue:** everybody can add songs. The host can move, remove or lock them, or have the next one drawn by lot.
- **Chat and stickers:** more than 100 of the arcade's own, with their sounds. Both can be silent or off.
- **Match result:** score, hits and chain side by side right after the song, and a graph of who was ahead.

<p align="center">
  <img src="docs/images/link-result.webp" width="50%" alt="The result of a match between four players, with a graph of who was ahead">
</p>

How to host and join: [Play with friends](#play-with-friends).

### A launcher

![The launcher with its three presets, the game folders and the sound output](docs/images/launcher.webp)

`Play.exe` has everything in one window: three presets, picture, sound, gameplay, controllers with a guided setup, and the folders of your game data.

- **Arcade** keeps the original picture and countdowns, **Classic** keeps the upright picture and adds the conveniences, **PC Enhanced** uses your whole screen and your monitor's full speed.
- **Get updates** fetches the newest build from this page and installs it. Your card, settings and controls stay.
- **Quick Start** goes straight to the song list, with your card.
- **IC cards:** keep up to six and choose one before you play. Each has its own scores, favorites, missions and coins. **New card** lets the game ask for a name and make one.
- **Earn songs** is a choice for each card. Everything is open at first. With it 49 songs are locked as in the arcade's list, and every three finished songs give a key for one of them (Esc, **Locked songs**). Rank S on the other three charts opens a song's Extra chart, and rank S opens the levels above 10 one by one. Switch back at any time, and nothing you have earned is lost.

![The page IC cards of the launcher: one card with everything open, one that earns its songs, and a new one](docs/images/launcher-cards.webp)

![The locked songs in a wide window: the jacket and levels of the chosen one, a search field, and how many keys there are](docs/images/locked-songs.webp)

### Sound and timing

- **Three ways to play sound:** Standard as before, Modern with less delay beside other programs, Exclusive with the least delay.
- **Timing calibration:** press along with a beat, first by ear, then by eye. The game measures how late your speakers and screen are and makes up for it. At 0 it runs exactly like the cabinet.

### Menus

![Song finder showing matching titles alongside difficulties and best scores](docs/images/wide-finder.webp)

Search by **title, artist, difficulty or level**, then narrow the results to favorites or uncleared charts. Press `*` or both sticks together in the finder to toggle a favorite. Your filters and selection stay in place when you return.

**Free Play** removes the song limit. Pause, retry or leave at any time. A three-count leads you back in after a pause. The time limits of the menus are off, and the song list opens at the last song you selected. You need neither coins nor a card reader. The game automatically backs up your card and restores the latest copy if necessary.

**Picked the wrong song?** On the screen for difficulty and items, press **Esc** (Start on a controller) or hold both sticks apart for a moment. An animated **Back** at the bottom shows the sticks. The song list comes back at the same song, and nothing is used up. The arcade had no way back there.

### Custom songs and a song editor

Players can make songs for the game and share them as one file, `.gcsong`. Nothing of your game files changes.

![The song editor: scenes at the left, the real game in the middle, and the timeline with music, sections, effects and notes](docs/images/editor.webp)

- **Add songs:** open **Songs** in `Play.exe` and drop the files on the window. They are checked first, and the page says what is wrong with one that cannot be used.
- **Play them:** they have a folder of their own, **Custom songs**, the last one under Genre, with their own scores. They unlock nothing and add nothing to your missions, trophies and coins. They are not in courses, random songs and Link Play.
- **Make your own:** `Editor.exe` takes a music file, finds tempo, beat and sections, and proposes notes for all difficulties. You place and change notes, scenes, objects and effects on a timeline, and the picture in the middle is the real game. **Test play** starts your song at once.
- **With an AI program:** the editor speaks MCP. Under Help, **Connect an AI (MCP)** shows how a program such as Claude works in the editor with you. Ctrl+Z takes its changes back.

Only share music that you may share.

![The page Songs of the launcher with three custom songs](docs/images/launcher-songs.webp)

### Missions, records and courses

![Today's missions and trophy rewards, records sorted by newest best score, and a custom three-song course](docs/images/missions-records-courses.webp)

- **Missions** refresh daily. Earn 1 trophy for each of the 3 daily goals and 2 more for finishing all three. First clears and long-term missions also earn trophies toward in-game rewards.
- **Records** cover all 2,867 charts. Filter by difficulty or level, sort by your latest personal bests and check the grade, score and date of each result.
- **Courses** offer 4 daily sets and 2 per level. Build up to 12 of your own with the same song finder you use in Free Play.

### Discord Rich Presence

Both options are **off by default**. Enable **Discord status** under **Gameplay** in the launcher or in the game options. You can then turn on **Discord covers**.

- **Discord status** shares your song, difficulty and elapsed time through the local Discord app. In a lobby it shares the player count. Your player name stays private.
- **Discord covers** sends the song title and artist to [MusicBrainz](https://musicbrainz.org) and checks the [Cover Art Archive](https://coverartarchive.org) for artwork. Discord displays the Groove Coaster icon when covers are off or the match is uncertain.

## Setup

For **Windows 10 or 11**.

### 1. Get the game

1. Download the newest `GC-4MAX-PC-Definitive-Edition-….zip` from the [releases](https://github.com/GabesCodes/groove-coaster-pc/releases/latest).
2. Extract the whole ZIP to a folder that you can write to, not to `Program Files`.

### 2. Game data

**You have to bring your own game files. None are included.** Only the 4.71 data is needed:

| You have | Songs |
|---|---|
| The 4.71 data only | 873 |
| The 4.71 data plus the 4.74 update folder | all 898 |
| Either of them plus a folder with the Switch songs | 199 more |

- **A 4.71 dump on its own is enough.** The update is optional.
- **4.71 is the base.** The code, menus, settings and song list come from it. The update only adds files that 4.71 lacks: those of 25 songs, and a few pictures and voices. The added songs run under the 4.71 rules.
- The 4.71 song list already names all 898 songs. Without the update, the 25 songs without files are not offered in song select.
- **Keep the update in its own folder,** with `stage` and `model` in it. Do not merge it into the 4.71 folder: it has its own settings and song list, which would replace those of 4.71.
- **The Switch songs are optional, too.** The game can also play songs, avatars and navigators of the Switch game that the arcade does not have, from a third folder in the formats of this one. You bring that folder yourself: none is included, and neither is a tool that makes one. The game's own files, songs and card stay as they are, and everything runs without it. More about it: [Game files](docs/guide/gamefiles.md#switch-songs).
- The files must already be readable. This project does not decrypt anything.
- Only the files of one dump have been tested so far. `Play.exe` warns if the settings (`system.cfg`) or the song list (`stage_param.dat`) differ from those.

How the folders should look, and checksums to compare yours with: [Game files](docs/guide/gamefiles.md).

### 3. Play

1. Start `Play.exe`.
2. On **Overview**, choose the folder that **contains** the 4.71 `data` folder, not `data` itself.
3. If you have the update, choose its folder, too. The same for a folder with the Switch songs.
4. Choose a preset, or set everything yourself, and press **Play**.

Nothing in your game folders is ever changed. The keys, and how to set up a controller, are under [Controls](#controls).

### 4. Updates

Press **Get updates** in the launcher. It asks this page for the newest build, shows what is new, and installs it when you choose **Update now**.

- Your card, records, settings, controls, HD artwork and game files stay as they are.
- The download is checked before anything is replaced. If something goes wrong, the build you have stays.
- The build before is kept in the folder `previous-build`. To go back, close everything and copy its files beside `Play.exe`.

### Build it yourself

You need these tools:

| Tool | What for |
|---|---|
| [Visual Studio 2022](https://visualstudio.microsoft.com/vs/older-downloads/) or its [Build Tools](https://aka.ms/vs/17/release/vs_BuildTools.exe), with the workload "Desktop development with C++" | Compiler |
| [CMake](https://cmake.org/download/) 3.20 or newer | Runs the build |
| [Python 3](https://www.python.org/downloads/windows/) | Packaging, tests and tools. Used here with 3.14 |
| [Git](https://git-scm.com/downloads/win) | Downloads the source |

Or install all of them from PowerShell:

```powershell
winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
winget install -e --id Kitware.CMake
winget install -e --id Python.Python.3.14
winget install -e --id Git.Git
```

Open a new PowerShell window afterwards, so that it finds them. Then:

```powershell
git clone https://github.com/GabesCodes/groove-coaster-pc.git
cd groove-coaster-pc
cmake --preset Win32
cmake --build --preset Win32
python decomp\tools\package.py My-Build
```

The playable build is now in `build\My-Build`.

### Optional: compare with the original

Only for people who work on the decompiled code. It needs the original program and the compiler from 2008:

1. **Python packages:** `python -m venv build\venv`, then `build\venv\Scripts\pip install -r decomp\tools\requirements.txt`.
2. **Your folders:** copy [config/paths.example.json](config/paths.example.json) to `private\paths.json` and enter them.
3. **The original program:** `game471.exe` beside the `data` folder. It must be the exact file whose SHA-256 is in `decomp/tools/image.py`. It is only read, never started.
4. **Visual C++ 2008:** Microsoft gave this compiler away as "Visual C++ Compiler for Python 2.7". Its own page is gone, the [Internet Archive has the file](https://web.archive.org/web/20210106040224/https://download.microsoft.com/download/7/9/6/796EF2E4-801B-4FC4-AB28-B59FBF6D907B/VCForPython27.msi) (84 MB). It is only unpacked, not installed. How to check and unpack it is under "Compiler source" in [FINDINGS](decomp/FINDINGS.md#compiler-source).

Then, for example:

```powershell
build\venv\Scripts\python decomp\tools\match.py --quiet       # compare every function with the original
build\venv\Scripts\python decomp\tests\test_arcade.py         # play through all screens
```

### Linux and other systems

Not supported now, and nobody has tried Wine. The game is a 32-bit Windows program that uses Direct3D 9 and DirectInput directly. Who wants to port it would begin with `port`, which has the window, input and files, and with the drawing code in `decomp/src`.

## Controls

The cabinet has two **boosters**, one for each hand. Each has a stick and a big button on top. In menus the stick chooses and the button confirms.

In a song you press a button, press both at once, hold one down, or flick a stick in the direction shown. All kinds of notes are explained in [Judging and scoring](docs/guide/judging.md).

### Keyboard

![Default keys: W, A, S, D and Space for the left booster, arrow keys and right Ctrl for the right one](docs/images/keyboard.svg)

F11 or Alt+Enter switches to full screen, Esc opens the menu, also to quit. The boosters' keys also work beside a controller.

To choose other keys, open **Controls** in `Play.exe`, pick **Keyboard only** in the list of a booster, and click a key or **Guided setup**. This is also the way for controllers that act as a keyboard.

### Controllers

An Xbox controller works at once, with both boosters on one controller:

| | Left booster | Right booster |
|---|---|---|
| Stick | Left stick or direction pad | Right stick |
| Button | A | B |

For anything else, or to change this, open **Controls** in `Play.exe`. It works with everything that Windows lists as a game controller, arcade sticks too.

![The page Controls of the launcher, with the bindings of both boosters](docs/images/launcher-controls.webp)

1. Plug in your controller, or one for each booster.
2. Click **Guided setup** for the left booster and press what it asks for. Do the same for the right booster.
3. Try it: the drawings light up when you press something.
4. Click **Save profile**. The game uses the new controls the next time it starts.

A controller that you plug in or switch on later is found too, as soon as no song is running.

**Shortcuts** are for controllers with few buttons, so that you do not need the keyboard for a menu. Open **Controls > Shortcuts**, click a line, press a button or hold several controls together, and let go.

| For example | |
|---|---|
| The button in the middle of a YuanCon | Menu, pause and back |
| The same button and a stick up | Find a song |
| Both hit buttons | Mark a favorite, in place of both sticks together |

![The page Shortcuts of the launcher: a button for the menu, and combinations for a favorite, the song finder and Link Play](docs/images/launcher-shortcuts.webp)

The menu leads to everything else: Link Play, the song finder, records, missions, courses and options. Combinations of the boosters alone count in menus only, because a song needs them itself. For the pause, take another button. Esc and F1 to F7 always work as well.

**Profiles** keep the controls of several controllers or players. "Two sticks" is the default above, "Wai Wai Party" is for the controller of that name, "Keyboard" is the keyboard alone, and "YuanCon keyboard mode" is for YuanCon's Groove Coaster controller after holding its left and middle button for 2 seconds. That switches the controller to its keyboard mode, right and middle back to its Switch mode, so press shortcuts with the middle button only shortly. If a booster does not answer with that one, use **Guided setup**: YuanCon does not say which keys it sends. Everything is written to `controls.ini`, which you can also edit by hand. [config/controls.example.ini](config/controls.example.ini) explains it.

## Play with friends

Everybody needs PC-26 or a newer build, and their own game data. Link Play is the third card on "Select game mode". From the song list, press **F7** or open the menu with Esc.

![The screen for the game mode, with the card Link Play](docs/images/link-card.webp)

**The host**

1. Choose **Host over the internet**. When Windows asks about the network, allow private and public networks. The question can be behind the game: Alt+Tab.
2. Wait for "Your router lets friends in".
3. **Copy the invitation** and send it to your friends, for example in a chat.

**Friends** copy the whole invitation, choose **Join a room** and press Ctrl+V.

Add songs, press **Ready**, and the match begins when everybody is ready. **T** writes in the chat, the keys **1 to 9** send stickers. In a match there is no pause; Esc twice leaves it. In one home, **Host at home** needs only a code of six letters.

**What others can see:** a friend's game connects directly to the host's. So your friends can see the host's internet address (IP). The other players' addresses are only visible to the host. Over the internet everything between the players is encrypted with a key that is only in the invitation, so **give it only to people you trust**. The port on your router is open only while there is a room.

| The host reads | What to do |
|---|---|
| Your router does not help | Forward TCP port 47147 to the host's PC in the router. Then enter the router's internet address under **My internet address** in the menu Link Play, and host again |
| Your provider shares your internet address | Let somebody else host |

If a friend reads "The host cannot be reached", it is usually Windows' firewall on the host's PC: open "Allow an app through Windows Firewall" and tick both boxes for `gc471_pc.exe`.

**Too slow in a match?** The game then makes its picture simpler by itself, and at last shows friends as points only. "Friends' view" in the menu Link Play chooses this by hand.

It is a beta: an earlier test build was played between two homes, but it has not met many different routers yet. A room at home is not encrypted. Link Play can be switched off under **Gameplay** in `Play.exe`.

## All builds

[CHANGELOG.md](CHANGELOG.md) tells what every build brought. Each has a tag, such as `pc-32`, and its source is in the history.

## How it works

| Folder | Contents |
|---|---|
| `decomp/src` | The decompiled game. Every function has a comment with its address in the original |
| `port` | What a cabinet has and a PC does not: window, input, files, the player's card, the clock. Also the movie player for the menus |
| `port/pc` | Everything that the PC edition adds |
| `port/launcher` | The launcher and its updates |
| `decomp/tools` | Compares our code with the original, counts the progress, builds the documentation |
| `decomp/tests` | Tests, most of them against the original |
| `docs/guide` | How a game goes from screen to screen, and how a press becomes a score |
| `config` | Examples for controllers and folders |

The PC edition and the arcade version are built from the same source. Changes to decompiled files stand between `#ifdef PC_EDITION` and `#endif`, and only files of the menus may have any. `test_pc.py` checks that. How the additions meet the game: [Around the game](docs/guide/port.md).

2,617 of the 2,637 decompiled functions compile to the same machine code as the original, byte for byte. Tests prove the other 20. What was learned about the original is in [decomp/FINDINGS.md](decomp/FINDINGS.md).

It was made with the AI models **Claude Opus 5.6** and **Codex**. What an AI says is not proof, so the code is checked against the original program.

## Work on it

[AGENTS.md](AGENTS.md) has the rules, all commands and how a build is released. It is written for people and for AI coding agents.

The documentation describes every function, type and variable. Build it with `python decomp\tools\docs.py --setup` (once, 54 MB), then `python decomp\tools\docs.py`, and open `build\docs\index.html`.

Never add game files, the original program, disassembly or Ghidra output to this repository.

## Legal

This is a fan project. It is not connected to Taito. Groove Coaster and all its contents belong to their owners.
