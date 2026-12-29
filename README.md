# Groove Coaster 4MAX: PC Definitive Edition

**English** | [日本語](README.ja.md)

![Groove Coaster 4MAX, PC Definitive Edition](port/launcher/banner.png)

**The arcade game Groove Coaster 4MAX Diamond Galaxy, remastered for the PC.** Every song plays exactly as in the arcade. Around the songs there is what a game at home needs: a launcher, wide and sharp pictures, pause and restart, Free Play, records, missions, courses, and matches with friends.

![Song select laid out for a wide screen](docs/images/wide-select.webp)

It is built on the [decompilation of the arcade version](https://github.com/GabesCodes/groove-coaster-decomp), which stays a project of its own: the arcade game as it was, without any additions.

**There are no game files in this repository or in its downloads.** Songs, charts, pictures and sounds belong to Taito and the artists. To play you need your own copy of the game's data, see [Setup](#setup).

## The songs are the arcade's

This is the one rule that nothing here may break: **charts, judging, timing, score, gauge, camera, effects and sound of a song stay exactly as in the arcade.**

- It is the original's code, recovered function by function. A test compares the machine code of everything that runs in a song with the arcade build.
- Whole songs are played side by side with the original program's judge. In 309,629 frames, also with songs that were paused again and again, not one differs.
- The game always judges 60 times a second, however many pictures your monitor shows.
- Whatever touches a song, such as timing delays or a sharper picture, does nothing until you switch it on.

## What the PC edition adds

### A launcher

![The launcher with its three presets, the game folders and the sound output](docs/images/launcher.webp)

`Play.exe` has everything in one window: three presets, picture, sound, gameplay, controllers with a guided setup, and the folders of your game data.

- **Arcade** keeps the original picture and countdowns, **Classic** keeps the upright picture and adds the conveniences, **PC Enhanced** uses your whole screen and your monitor's full speed.
- **Get updates** fetches the newest build from this page and installs it. Your card, settings and controls stay.
- **Quick Start** goes straight to the song list, with your card.

### Picture

![A song whose scenery goes on across a wide screen](docs/images/wide-song.webp)

- **Wide picture:** the menus are laid out for 16:9 and 21:9, and the scenery of a song goes on to the edges of the screen. Track and notes stay where they are.
- **Sharpness:** tracks and scenery with 2 or 3 times the pixels.
- **Smooth motion:** as many pictures a second as your monitor can show, such as 120 or 144.
- **Faster display** and **Variable refresh** bring the picture to the monitor sooner, also with G-Sync and FreeSync.
- **HD artwork:** the menus can show sharper jackets, lettering, navigators and menu graphics from a pack in the folder `HD`. No pack is included here.
- **Beside the picture:** if you prefer the upright picture, the sides show the song, your best result and today's missions.

### Link Play (beta)

![A Link Play room in a wide window: chat and stickers, the players and the song, and the queue](docs/images/link-room.webp)

Two to four players play the same song at the same time and see each other live, over the internet or at home. One of them hosts, right in the game. **No server, no account, nothing to pay.**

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

### Sound and timing

- **Three ways to play sound:** Standard as before, Modern with less delay beside other programs, Exclusive with the least delay.
- **Timing calibration:** press along with a beat, first by ear, then by eye. The game measures how late your speakers and screen are and makes up for it. At 0 it runs exactly like the cabinet.

### Menus

![Six pages of the PC edition: records of every chart, three missions for today, four courses for today, finding a song, a paused song, and the options](docs/images/menus.webp)

![The song finder in a wide window: the chosen song with its jacket and charts, and the list of what was found](docs/images/wide-finder.webp)

- **Pause, restart and leave** a song at any time. It goes on after a count of three.
- **Practice** a part of a song: skim to it, set its start and end, and repeat it without a stop. Nothing of it counts.
- **Free Play:** as many songs as you like. **Favorites** have their own tab.
- **Find a song** by title, artist, difficulty or level, or show only your favorites or what you have not cleared. In a wide window the chosen song stands large beside the list, with your best results.
- **Records** of all 2,867 charts: best scores, ranks, progress by level.
- **Missions:** three new ones every day and long ones, for the game's own rewards.
- **Courses:** four new ones every day, two for each level, and up to twelve of your own.
- No countdowns, coins or card reader. The song list opens where you left it.
- **Discord status**, off until you switch it on: friends on Discord see the song you play, its difficulty and the time since it began. For this the game only talks to the Discord program on your own PC. It never sends your player name, and of a room only how many are in it.
- **Discord covers**, off as well: the status also shows the cover of the song. For this the game sends title and artist to [MusicBrainz](https://musicbrainz.org), and asks the [Cover Art Archive](https://coverartarchive.org) whether there is a picture. Discord loads it from there. Without a certain match, and while this is off, Discord shows the Groove Coaster icon.
- Your card is copied by itself, and a damaged one is replaced by the newest copy.

## Setup

For **Windows 10 or 11**.

### 1. Get the game

1. Download the newest `GC-4MAX-PC-Definitive-Edition-….zip` from the [releases](https://github.com/GabesCodes/groove-coaster-pc/releases/latest).
2. Extract the whole ZIP to a folder that you can write to, not to `Program Files`.

### 2. Game data

**You have to bring your own game files. None are included.** There are two ways to play:

| You have | Songs |
|---|---|
| The 4.71 data only | 873 |
| The 4.71 data plus the 4.74 update folder | all 898 |

- **A 4.71 dump on its own is enough.** The update is optional.
- **4.71 is the base.** The code, menus, settings and song list come from it. The update only adds files that 4.71 lacks: those of 25 songs, and a few pictures and voices. The added songs run under the 4.71 rules.
- The 4.71 song list already names all 898 songs. Without the update, the 25 songs without files are not offered in song select.
- **Keep the update in its own folder,** with `stage` and `model` in it. Do not merge it into the 4.71 folder: it has its own settings and song list, which would replace those of 4.71.
- The files must already be readable. This project does not decrypt anything.
- Only the files of one dump have been tested so far. `Play.exe` warns if the settings (`system.cfg`) or the song list (`stage_param.dat`) differ from those.

How the folders should look, and checksums to compare yours with: [Game files](docs/guide/gamefiles.md).

### 3. Play

1. Start `Play.exe`.
2. On **Overview**, choose the folder that **contains** the 4.71 `data` folder, not `data` itself.
3. If you have the update, choose its folder, too.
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

**Profiles** keep the controls of several controllers or players. "Two sticks" is the default above, "Wai Wai Party" is for the controller of that name, "Keyboard" is the keyboard alone, and "YuanCon keyboard mode" is for YuanCon's Groove Coaster controller after holding its left and middle button for 2 seconds. If a booster does not answer with that one, use **Guided setup**: YuanCon does not say which keys it sends. Everything is written to `controls.ini`, which you can also edit by hand. [config/controls.example.ini](config/controls.example.ini) explains it.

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

[CHANGELOG.md](CHANGELOG.md) tells what every build brought. Each has a tag, such as `pc-24`, and its source is in the history.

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
