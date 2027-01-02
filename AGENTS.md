# Working on the PC edition

This branch is the PC edition: the finished arcade decompilation, tag `arcade-1.0`, plus conveniences for playing at home. `gc471_pc.exe` is the PC edition. `gc471_arcade.exe` is still built from the same sources and stays the arcade game as it is.

## The hard rule: songs are the arcade's, 1:1

Whatever happens in a song stays exactly as in the arcade game: charts, judging, timing, score, gauge, chain, camera, scenery, notes, effects, sound. Additions go around the songs, never into them.

- **Files of the songs are not changed.** Decompiled files may only differ between `#ifdef PC_EDITION` and `#endif`, and only those in `MENUS` in `decomp/tests/test_pc.py`. The test compares the machine code of all others in both programs, function by function. A file only joins `MENUS` or `PORT` if nothing in it runs during a song.
- The owner has given that yes for three things, on 2026-12-23: the timing delays, restarting a song, and leaving it. Pause belongs to them. On 2026-12-24 also for a sharper picture and for more than 60 pictures a second, with the judge at 60 as always. On 2026-12-25 for scenery beside the game's picture in a wide window. On 2026-12-28 for practice: a part of a song again and again, of which nothing counts. All are without effect until the player uses them.
- Another feature that has to touch a song (displays over the song, vibration) needs the owner's yes for exactly that, must be off or without effect at first, and needs a test that judge and score stay the same in every frame.
- **Build on this code.** The home version before it (tag `home-version-final`, not public) is only a list of ideas. Its code is not taken over.
- The original's game files are never changed or shipped. New pictures are made while the game runs, see `port/pc/cards.cpp`.
- No feature the owner has not asked for.

Before every commit: `match.py --quiet` (2,617 of 2,637), `test_pc.py`, and `docs.py`. After changes near a song also `test_whole.py`, then `test_whole.py --arcade --exe <full path of gc471_pc.exe> --more "--free 99"`, which plays whole songs inside Free Play and compares every frame with the original. The same with `--more "--free 99 --holds 400"` pauses every song again and again, and with `--restart 700` begins each one again. `test_late.py` proves the timing delays, `test_picture.py` the larger and smoother picture, `test_widescreen.py` the wide one.

What the PC edition keeps goes into `pc.ini` (`port/pc/store.hpp`), never into `arcade.sav`: the arcade program has to read the card. Its menus are pages, see `port/pc/pages.hpp`. All options for the test player are at `arguments()` in `port/flow/main.cpp`.

## Custom songs come from strangers

`port/custom/check.hpp` is all that stands between a downloaded song and the original's loaders. Read "Custom songs" in `docs/guide/port.md` before changing it, and never allow something there without reading what the game does with it. `test_custom.py` has to refuse every harmful song.

## Launcher check for every PC change

Check the launcher whenever working on this edition. For every new or changed player option, update both the in-game menu and Play.exe in the same change. Check keys, defaults, conflicts, presets, launch-only behavior and the clean first run. Keep the current dark header artwork. Link Play has its switch there; its other settings are in the game.

- Launcher code lives in `port/launcher.cpp` and `port/launcher/`. Use the game's `test-profile/pc.ini` and preserve unknown keys. Controls share `port/mapper_session.hpp` and `controls.ini`. In-game settings use `Play.exe --controls`.
- Build the launcher, game and legacy mapper test target. After `test_pc.py` and `test_mapper.py`, make a new clean package with `py decomp/tools/package.py --share`. Run `py decomp/tests/test_launcher.py build/<name>.zip`, `test_update.py` and check the screenshots in `build/decomp/launcher`. Verify both base-only and updated launches.
- Share only the ZIP made by `--share`. Local build folders may contain private paths, game files, HD packs, controller IDs or saves.

## Releasing a build

"Get updates" in the launcher takes the release that GitHub calls the latest, in the repository of `port/version.hpp`. Give one to players only when the owner says so.

1. Raise `BuildNumber` in `port/version.hpp` and write what is new at the top of `CHANGELOG.md`, for players.
2. Build, run the tests, commit. `package.py --share` makes `build/GC-4MAX-PC-Definitive-Edition-<number>.zip` from a clean tree. `test_launcher.py` and `test_update.py` have to pass.
3. Tag the commit `pc-<number>`, push the branch and the tag, then `gh release create pc-<number> <the ZIP> --title "PC-<number>" --notes-file <the part of CHANGELOG.md>`. Tag and name of the ZIP have to be exactly like this, the launcher refuses anything else.
4. `test_update.py --github` asks the real repository.

An update never changes `controls.ini` and `control-profiles`, and refuses a ZIP with `test-profile`, `HD` or `game-data.ini` in it. The build before has to understand the new release, so do not change these names.

What follows are the rules of the arcade decompilation. They hold here too, except that this branch has new features.

# Working on the decompilation

Rules and commands for everybody who changes something here, people and AI models. If `private/AGENTS.md` exists, read it first: it has the rules of the owner of this copy, and they win.

## The goal

C++ source that recreates the functions, classes and structures of `game471.exe`, checked against it function by function, and that builds a playable offline Windows EXE. The arcade game as it is: no new features, and no "improvements" to how it plays.

**Left out on purpose:** the test menu, the network and its screens, play between linked cabinets, the dongle, `PTLCRYPT`, the encryption of `game.dat` and `game.inf`, and online authentication. Put offline answers at those borders in `port/flow`, never a way around the protection.

## Rules

- **The original wins** over our code, our notes and Ghidra's output. Settle questions with an experiment that others can repeat.
- **Never commit** the original program, game files, raw disassembly, Ghidra output, saves, keys, or paths of a computer.
- The original program is only read, and single functions of it run in a CPU emulator. No test starts it.
- Never bypass the checks that tell versions of the game's files apart.
- Do not change a test's expected result to make it pass. Report failures plainly.
- Tests use profiles of their own under `build/`.
- Small commits that name the addresses covered and the proof.
- Every function, type, field and variable has a description, see [docs/guide/style.md](docs/guide/style.md).

## What counts as proof

Every function has one status in `decomp/functions.csv`, which `functions.py` writes:

| Status | Meaning |
|---|---|
| `matched` | Compiles to the same instructions, allowing only for relocated addresses |
| `equivalent` | Not matched, but tested against the original in the emulator |
| `drafted` | Written, not proven |
| `stubbed` | Deliberately replaced at a border, with a reason |
| `library` | Engine, middleware or runtime code |
| `unknown` | Not decompiled. `decomp/areas.csv` says what it belongs to |

- `equivalent` needs tests that reach every branch or list what they miss, edge cases, real data of the charts, 24-bit x87 precision, and a control that must fail.
- A picture or a play that looks right is not proof. Neither is somebody's review.
- Compute progress with the script, never by estimate, and say what the number leaves out.

## How the source is built

- **`decomp/src`** is written so that Visual C++ 2008 accepts it, ASCII only. Each function has its address in the line above: `// FUNCTION: GC471 0x005d0e00`. `// EXTERN:` names one that is only called.
- **One source, two builds.** `PORT_FILES` marks the few lines where the playable build must differ, because the original could crash there or because today's library containers have another size. The matching build never sees them.
- **`port`** has everything that is not the original's. Code written by hand there in the place of an original function is where faults hid. Recover and match the original's, or give the reason in `used.py`.
- The EXE is Win32 only.
- Statuses and names set by hand go into `decomp/status.json`, never into the CSV files.

### Adding a function

1. `pseudo.py <address>` for a first idea (needs Ghidra), `lift.py` for exact statements of unoptimized code.
2. Write it into the file of its class, with its address and description.
3. `match.py --quiet` compares. `drafts.py` shows how far each draft is. When only stack slots differ, `rename.py` looks for names that fit.
4. After renamed library calls: `match.py --learn` first.
5. When it matches, or when a test proves it: `match.py --quiet --record`, `functions.py`, `shared.py`, `functions.py`, `used.py --stubs`, then the tests.

## Commands

All from this folder. `py` stands for `build\venv\Scripts\python`. The README says what they need.

```powershell
cmake --preset Win32
cmake --build --preset Win32
py decomp\tools\package.py <name>          # a playable build in build\<name>
py decomp\tools\hd_pack.py <artwork> <HD>  # a pack of HD pictures, never part of a build or of Git
```

| Tool in `decomp\tools` | What it does | Time |
|---|---|---|
| `match.py --quiet` | Compares every function byte for byte. Exit code 1 as long as one does not match: 2,617 of 2,637 do, tests prove the other 20 | 40 s |
| `functions.py`, `--check` | Writes the table of functions and reports the progress | 30 s the first time |
| `shared.py`, `--check` | Library templates and inline functions, and whether something is missing | 45 s |
| `used.py`, `--check` | What the EXE uses that is not a proven match | 30 s |
| `reach.py` | What the original never runs | 10 s |
| `script.py 699000` | The steps of a screen of the original | 15 s |
| `docs.py --setup`, `docs.py` | Fetches Doxygen once (54 MB), builds the documentation in `build/docs` and checks it | 35 s |

| Test in `decomp\tests` | What it proves | Time |
|---|---|---|
| `test_match.py`, `test_shared.py`, `test_docs.py` | That the tools above notice mistakes | 1 min each |
| `test_links.py` | Aliases, tables and class layouts | 40 s |
| `test_tables.py` | The scripts of the screens | 50 s |
| `test_whole.py`, then `--arcade` | Whole songs with imperfect input, judge and score in every frame. The second run plays the same inside the EXE | 80 s each |
| `test_stage.py`, `--step 1` | Chart loading and camera. All charts with `--step 1` | 1 to 2 min |
| `test_select.py` | Song and difficulty select | 2 min |
| `test_credit.py`, `test_frame.py`, `test_buttons.py` | Order of the screens, of one frame, and held buttons | 10 s each |
| `test_settings.py`, `test_config.py` | Settings files | 35 s each |
| `test_pc.py`, `--code` | The PC edition: songs have the same machine code as in the arcade program, and everything it adds works | 60 s |
| `test_practice.py`, `grades` `card` `pages` `wild` `sound` | The PC edition's practice: every round has the same grades as the whole song, nothing of it counts, and the music is at its place. Each part can run by itself; `sound` needs a quiet computer. After `test_whole.py` and `test_pc.py` | 3 min |
| `test_records.py` | The PC edition's records page shows what the card says, and does not change the card | 40 s |
| `test_missions.py` | The PC edition's missions count what was played, by the card before and after, and their trophies become the game's own rewards | 60 s |
| `test_courses.py` | The PC edition's courses have the right songs, follow each other with the right total, and take nothing from the card when they are stopped | 60 s |
| `test_picture.py`, `--loose`, `--rows` | The PC edition's picture: drawn again it is identical, nothing comes loose with smooth motion, the pace on monitors from 60 to 240 Hz, a graphics card that is late, and one whose textures have longer rows (`--rows`). Needs `soft9` and the card of `test_pc.py` | 3 min |
| `test_sides.py` | The PC edition: a player begins with the card, the song list never halts for a preview, and what is beside the picture is right and leaves the picture alone | 60 s |
| `test_widescreen.py`, `--songs`, `--windows`, `--menus` | The wide picture: the game's own picture is the same in every pixel, beside it there is only scenery, no seam, pause, leaving, a minimized window, windows of ten sizes, and that the wide menus leave nothing out. Needs `soft9`. After `test_pc.py` | 15 min |
| `test_finder.py`, `--quick` | The song finder: search, choices, favorites, a guest, a chart for a course, and its pictures in windows of five shapes. `--quick` without the pictures. Needs `soft9` and the card of `test_pc.py` | 3 min, `--quick` 1 min |
| `test_discord.py`, `--covers`, `--songs` | The status on Discord against a stand-in: form, times, pause, a Discord that comes late, goes, refuses, hangs or sends nonsense. The covers of songs against a stand-in for their servers, which `--covers` tests alone. `--songs` plays whole songs with it switched on. After `test_pc.py`, `--songs` after `test_whole.py` | 4 min, `--covers` 1 min, `--songs` 7 min |
| `test_link.py`, `--plays`, `--view` | Link Play: recorded plays give the same judge and score in every frame, wrong ones are noticed, the own picture is the same in every pixel beside friends, and what happens when a copy or the game ends. Needs `soft9` and the plays of `test_whole.py` | 15 min |
| `test_room.py`, `--only lag` | Link Play over the network: rooms, matches of two and four, over the internet too, with lag, lost packets, cut connections, ended games, leaving, the menus, chat, stickers and queue, picking songs, and players who send lies. All on this computer. Needs `soft9` and the card of `test_pc.py`, and a computer with nothing else to do | 12 min |
| `test_seal.py` | The encryption between players and the invitation against a second implementation, damaged messages, and opening a port on a stand-in for a router. Needs the package `cryptography` | 30 s |
| `test_relay.py` | The open port of a room, attacked for half a minute, with a check of memory | 1 min |
| `test_hd_pack.py` | That the tool for packs leaves out what does not belong to the game's files: another number, other pixels, a damaged picture | 30 s |
| `test_hd.py`, `--pack <HD>`, `--menus`, `--reload`, `--titles` | HD pictures: with a pack made of the game's own files the menus look the same, at the right place and with every face; broken packs, the budget, lost textures, that songs are untouched, and every graphic of the menus by itself, reading another pack while a menu is open, and the titles of the player. `--pack` looks at a real pack too, `--menus` only at the graphics, `--reload` at the reading, `--titles` at the titles, with a real pack at every one of them. Needs `soft9`. After `test_pc.py` | 40 min, `--menus` 20 min, `--reload` 5 min, `--titles` 10 min |
| `test_switch_pack.py`, `--covers`, `--pack <folder>` | The optional folder with the Switch songs: played with it, the same card without it and in the arcade program, back again, damaged folders and files, and its covers in full size, which `--covers` tests alone. `--pack` also loads every chart of a real folder. Needs `soft9` | 5 min, `--covers` 3 min, `--pack` 8 min |
| `test_sound.py` | The modern way of the sound: a song's music compared with its file, and the menu for it. Silent. After `test_pc.py` | 1 min |
| `test_menu_style.py` | Draws thirteen PC menus with `soft9` and checks their headings and cursor or content. After `test_pc.py`. See `build/decomp/menu-style/<menu>/preview.png` | 3 to 5 min |
| `test_late.py` | The PC edition's timing: a delay that is set makes up for a player who is as late. After `test_whole.py` | 40 s |
| `test_mapper.py` | That the game understands what `Controls.exe` writes, and its window with simulated controllers. Unplug real Xbox controllers first: their triggers count instead of the simulated ones, and "An own controls" fails | 30 s |
| `test_back.py` | The PC edition's way back from the settings of a song to the song list: by the key and by both sticks, early, late, out of the item shop, as a guest and with time limits, and that nothing is used up. After `test_pc.py` | 30 s |
| `test_cards.py` | The PC edition's cards: several of them, each with its own files, and those that earn their songs: what is locked, keys, and everything open again. After `test_pc.py` | 1 min |
| `test_shortcuts.py` | The PC edition's shortcuts: their rules, what the mapper takes, menus, pause, restart and favorites in the game, a simulated controller from `controls.ini` on, and that songs are the same with them. Needs `soft9` and the card of `test_pc.py` | 45 s |
| `test_custom.py`, `--seen` | Custom songs: tempo and random songs, damaged and harmful files, the editor by a script and by an AI program, a robot that plays what it has made, scores, and that they unlock nothing. `--seen` also the live picture. Needs `gc471_editor`, `gc471_songcheck`, `gc471_songmake` and the card of `test_pc.py` | 3 min |
| `test_update.py` | "Get updates" against a stand-in for GitHub: whole updates, damaged and wrong downloads, a running game, closing in the middle. Works without a display | 10 s |
| `test_append.py`, `test_lamps.py`, `test_profile.py` | Functions that do not match | 1 min each |
| `test_movies.py`, `--all` | The movie player on every movie of the menus. `--all` plays every label | 2 and 20 min |
| `test_arcade.py` | The EXE through all screens, damaged files and cards, quitting and saving | 30 s |
| `test_tour.py`, `--parts 1/8` | Every chart loads and starts in the EXE. The time depends on the disk | 5 to 20 min |
| `run_wild.py` | A player who presses anything, for hundreds of games | 15 min |

- Programs that run `match.py` side by side need a folder each: set `GC_MATCH` to a different name for each. Otherwise all but one fail.
- Do not run `test_arcade.py`, `test_pc.py`, `test_records.py`, `test_missions.py`, `test_courses.py` or `test_sides.py` beside other runs of the EXE or while the computer is busy: the song list loads on a thread that then gets no time.
- **Pictures without a display:** build the target `soft9` and copy `build/Win32/soft9/Release/d3d9.dll` beside a *copy* of the EXE. `gc471_arcade --fast --auto --frames 9700 --shots 40 <folder>` then saves pictures of a whole song. `--headless` draws nothing. All options are at `arguments()` in `port/flow/main.cpp`.
- **Memory checks:** configure a second build in `build/asan` without options, then again with `-DCMAKE_CXX_FLAGS="-DWIN32 -D_WINDOWS -EHsc -fsanitize=address -bigobj"` (CMake's first test of the compiler fails with it), put `clang_rt.asan_dynamic-i386.dll` beside the EXE, and give the folder to `test_arcade.py --asan build/asan/Release`.
- The scan of the original is kept in `build/scan.json`. Delete it after changing `scan.py`.
