# Groove Coaster 4MAX decompilation

**English** | [日本語](README.ja.md)

The arcade game **Groove Coaster 4MAX Diamond Galaxy**, version 4.71, as C++ source code that you can read, build and play on a normal Windows PC.

<p align="center">
  <img src="docs/images/title.jpg" width="24%" alt="Title screen">
  <img src="docs/images/select.jpg" width="24%" alt="Choosing a song">
  <img src="docs/images/play.webp" width="24%" alt="Twelve seconds of Scarlet Lance on Extra, without sound">
  <img src="docs/images/result.jpg" width="24%" alt="Result of a song">
</p>

Title, song select, "Scarlet Lance" on Extra and its result, drawn by this program and played by the game's own demo player. What they show belongs to Taito and the artists.

The source was recovered from the original program, function by function. It is not a remake: compiled with the original's compiler, Visual C++ 2008, it gives the same machine code as the original, byte for byte. Tests prove the 20 functions that do not. Compiled with today's Visual Studio, it becomes an EXE that runs by itself.

**There are no game files in this repository.** Songs, charts, pictures and sounds belong to Taito and the artists. To play you need your own copy of the game's data.

## Why

**The goal is to play Groove Coaster at home, one-to-one with the original arcade release:** the same timing, scoring, camera, menus and songs.

Groove Coaster machines are slowly disappearing from arcades, and the game no longer gets updates. The original program is no help at home. It expects the cabinet around it: two boosters with sticks and buttons, a card reader, a coin box, lamps, a dongle, and a server that has since been switched off. Until now, a PC could only run it with an arcade loader, which starts the original EXE and pretends to be the missing hardware.

Here the game itself is rebuilt from source:

- **No original EXE, no loader, no emulator.** `Play.exe` starts the game like any other program.
- **The rules are the original's,** because it is the original's code: judging, scoring, gauge, camera, menus, rewards.
- **It works offline.** Small replacements answer where the game asks for cabinet or server. What they do differently, and why, is listed in [FINDINGS](decomp/FINDINGS.md#what-our-program-does-differently).

It is **not made for a real cabinet**. It does not talk to the cabinet's boosters, card reader or lamps, and nobody has tried it on one.

## How it was made

With **Claude Opus 5.6**, an AI model, and occasional reviews by **ChatGPT Astra 6.3**. What an AI says is not proof, so the decompiled functions are checked against the original program, see [How it works](#how-it-works).

## How far it is

| | |
|---|---|
| Functions of the game that belong to this project | 2,354 |
| Of these, proven to be the same as the original | 2,235 |
| Replaced on purpose, each with a written reason | 119 |
| Left to do | 0 |

The other 1,939 functions of the game are left out on purpose: the test menu, the network and its screens, play between linked cabinets, the dongle, lamps and other hardware, and code that the original never uses. The engine, the movie player for the menus and the libraries are not counted. The movie player here is our own, written after the original's and compared with it.

A game runs from the title to game over: card, name entry, customize, song and difficulty select, the song, results, rewards, and the attract screens. 898 songs with 2,867 charts load, including those of the update to 4.74, which run under the rules of 4.71.

**Not proven:** nobody has compared the picture with a real cabinet yet.

## Setup

This builds and runs on **Windows 10 or 11** only. The original compiler is *not* needed to play.

### 1. Install the tools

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

Open a new PowerShell window afterwards, so that it finds them.

### 2. Get the source and build it

```powershell
git clone https://github.com/GabesCodes/groove-coaster-decomp.git
cd groove-coaster-decomp
cmake --preset Win32
cmake --build --preset Win32
python decomp\tools\package.py My-Build
```

The playable build is now in `build\My-Build`.

### 3. Game data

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

### 4. Play

1. Start `build\My-Build\Play.exe`.
2. Choose the folder that **contains** the 4.71 `data` folder, not `data` itself.
3. It asks whether you have the update. Answer Yes and choose its folder, or No to play without it.

It asks only once and never changes anything in your game folders.

**To add the update later,** open `game-data.ini` beside `Play.exe` and write the folder behind `diff474=`, without quotes:

```ini
diff474=D:\Games\update-474
```

Or delete `game-data.ini`, then `Play.exe` asks for both folders again.

The keys, and how to set up a controller, are under [Controls](#controls).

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

F11 or Alt+Enter switches to full screen, Esc quits. These keys always work, also beside a controller, and cannot be changed.

### Controllers

An Xbox controller works at once, with both boosters on one controller:

| | Left booster | Right booster |
|---|---|---|
| Stick | Left stick or direction pad | Right stick |
| Button | A | B |

For anything else, or to change this, start **`Controls.exe`** in the folder of the game. It works with everything that Windows lists as a game controller, arcade sticks too.

![The window of Controls.exe with an Xbox controller. The left button and the right stick are being used and light up](docs/images/controls-exe.png)

1. Plug in your controller, or one for each booster.
2. Click **Set up step by step** for the left booster and press what it asks for: the button, then the stick to the right, then up. Do the same for the right booster.
3. Try it: the drawings light up when you press something.
4. Click **Save**. The game uses the new controls the next time it starts.

Good to know:

- To change a single control, click it and press the new one. The ✕ beside it removes it.
- **Or buttons** is for controllers whose directions are buttons.
- **Stick reacts at** sets how far you have to push the stick.
- **Profiles** keep the controls of several controllers or players. Choose one and save to use it. "Two sticks" is the default above, "Wai Wai Party" is for the controller of that name.

`Controls.exe` never changes the game. It writes its profiles and `controls.ini`, which you can also edit by hand. [config/controls.example.ini](config/controls.example.ini) explains it.

## How it works

| Folder | Contents |
|---|---|
| `decomp/src` | The decompiled game. Every function has a comment with its address in the original |
| `port` | What a cabinet has and a PC does not: window, input, files, the player's card, the clock. Also the movie player for the menus |
| `decomp/tools` | Compares our code with the original, counts the progress, builds the documentation |
| `decomp/tests` | Tests, most of them against the original |
| `docs/guide` | How a game goes from screen to screen, and how a press becomes a score |
| `config` | Examples for controllers and folders |

One source, two builds:

1. **The matching build** uses Visual C++ 2008, the original's compiler. `match.py` compares the result with the original program: every instruction, and every address in it.
2. **The playable build** uses today's compiler and adds `port`.

Where a function cannot match byte for byte, a test runs the original function in a CPU emulator beside ours, gives both the same input, and compares the results. The emulator is a tool for tests. The game does not need it.

[decomp/FINDINGS.md](decomp/FINDINGS.md) tells what was learned about the original, what our program does differently and why, and what is not proven. The status of every single function is in [decomp/functions.csv](decomp/functions.csv).

## Work on it

[AGENTS.md](AGENTS.md) has the rules, all commands and how a new function is added. It is written for people and for AI coding agents.

The documentation describes every function, type and variable. Build it with `python decomp\tools\docs.py --setup` (once, 54 MB), then `python decomp\tools\docs.py`, and open `build\docs\index.html`.

Never add game files, the original program, disassembly or Ghidra output to this repository.

## Legal

This is a fan project. It is not connected to Taito. Groove Coaster and all its contents belong to their owners.
