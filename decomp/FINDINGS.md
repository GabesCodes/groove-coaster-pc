# Findings about the 4.71 program

What was learned about the original, and how it was checked. Addresses are virtual, image base `0x400000`. "Open" marks what is not proven. Findings that belong to one function are in its description in `decomp/src`, oddities under `@quirk` and doubts under `@unsure`.

- [The binary](#the-binary) · [Matching](#matching) · [Code map](#code-map) · [What is decompiled](#what-is-decompiled)
- [Precision](#floating-point-precision) · [Judging](#judging-and-scoring) · [Charts](#charts-notes-and-hit-audio) · [Drawing](#drawing) · [Game flow](#game-flow) · [Boot and main loop](#boot-main-loop-and-end) · [Movies](#movies)
- [Errors of the original](#errors-of-the-original) · [What our program does differently](#what-our-program-does-differently)
- [How it is proven](#how-it-is-proven) · [Data](#data) · [Versions after 4.71](#versions-after-471) · [Misleading names](#misleading-names) · [Compiler source](#compiler-source)

## The binary

- `game471.exe`, SHA-256 `fead3bd4d0e0985f101965edc417dd2b96522f8716ff789d84618feb0d7a2522`, 32-bit, built 2020-11-09. The PDB was called `game_master.pdb` and is not available.
- **The file is a memory dump of a running game.** `game.exe` beside it has the same code and differs in 118 bytes of data. So values in `.data` need not be starting values.
- Linker 9.0. The Rich header names, by number of object files: C++ build 30729 (product `0x84`) 418, C++ with link-time code generation (`0x8A`) 308, C (`0x83`) 203, MASM (`0x95`) 58. So the compiler is Visual C++ 2008 SP1, 15.00.30729.
- `.text` begins at `0x401000`, `.rdata` at `0x6AD000`, `.data` at `0x72F000`.
- Class names survive in the RTTI: 1,096 virtual tables have one. The names of functions, fields and variables are lost.
- The engine is GameWare 2.2.47, namespace `gw`. The menus are movies of a library with the namespace `Anim`.

## Matching

Flags: `/Od /Oi /fp:fast /GS /EHsc /MT /Gy /Zi /GL`, everything linked at once with `/LTCG`. Without `/fp:fast` the compiler adds float stores that the original lacks.

- **All files are linked at once,** as in the original. `match.py` compiles them, links them, puts empty functions in the place of everything that is not decompiled, and compares the result. Compiled alone, a file cannot have three things: arguments in registers for the optimized settings reader, no exception states around calls that cannot throw, and nothing lost of shared helpers. The settings reader comes last, because a shared helper is taken from the first file that has it.
- **Under link-time code generation a caller only matches when the functions it calls are shaped like the original's.** Registers come from the callee's body.
- **Local variables go to stack slots by a 16-bucket hash of their names,** inner scopes after outer ones, later declarations first within a bucket. `slots.py` and `rename.py` find names that fit. So a name can be right for the compiler and still not be the original's.
- **The stack tells the source's shape.** Variables of inner blocks come after those of outer ones, in the order of the blocks. A call whose result is used at once leaves its value among the unnamed ones at the end. Arrays are aligned to 8 bytes under `/GS`, so the size of a buffer is only known to within 8. Arrays of 64 bytes and more are aligned to 8 too, so a gap of 4 in front of 128 bytes of texts means one table, `char[4][32]`.
- Float comparisons load the right operand first: `a < b` gives `fld b; fcomp a; test ah,41h; jne`. An integer operand is always loaded first with `fild`.
- Clamps come from the `min` and `max` macros of `windows.h`, so arguments are evaluated twice. `abs(float)` is the C++ overload of `math.h` (`004360C0`).
- **An `if` with an empty body leaves a trace.** Its code is dropped, but it has used up a register, so every later statement picks the next one. When registers are shifted by one from some statement on, look for a check without a body there, a debug message once. Only a check that reads a member counts, and any such check gives the same bytes, so its text is a guess.
- `return 0;` inside a `while` with a condition, and a `break` that nothing reaches, leave a jump. A pair of jumps in the original means one of those.
- `throw()` on a constructor changes the code of `new`: without it there is one more temporary.
- **Debug information changes the code** of functions with 16-byte alignment (matrices): `sub esp,8` and a copy of the return address at the start. That is how `/Zi` was found.
- **Range checks have two forms.** `windows.h` changes `__analysis_assume` into an empty loop, which unoptimized code keeps. The original has templates of both kinds, depending on which header came first in the file a copy was taken from. `shared.py` compiles both orders.
- `operator[]` and `at()` of a vector differ only in what they do for a wrong position. The original's own call of `_Xran` (`00426690`) tells the two apart.
- Ghidra's names are unreliable for tiny game functions. It calls the getter `004010F0` `_AfxAygshellState`. Trust them only inside the runtime.

## Code map

| Range | Content |
|---|---|
| `401000`-`452000` | Inline and template code from the game's object files: game, engine and library mixed. Mostly `/Od` |
| `452000`-`4C2000` | The engine. Mostly optimized, but `46C000`-`476000` and `4B0000`-`4C2000` are `/Od` |
| `4C2000`-`4CE000` | Screens of the test menu and some drawing of `Anim` |
| `4CE000`-`504B8E` | The movie player library `Anim`, optimized |
| `504B8E`-`52C000` | C and C++ runtime |
| `52C000`-`54E000` | DirectShow base classes, controllers for rankings and cards, optimized |
| `54E000`-`66C000` | The game, `/Od` |
| `66C000`-`684000` | End of the runtime, then exception funclets |
| `684000`-`6AA9BC` | Static initializers and `atexit` destructors |

## What is decompiled

`functions.csv` has a row for each of the 14,774 functions that `scan.py` finds, plus 5,007 exception funclets that belong to them. `functions.py` counts them. A function's scope comes from its class name where the RTTI has it, otherwise from the ranges above, so rows near a border can be wrong.

`areas.csv` says what each function belongs to that is not decompiled. **Left out on purpose:** the test menu, the network and its screens (stamps, event rewards and rules, event results, unlock shop, ranking, hit chart), play between linked cabinets, the dongle and the encryption, lamps, motors, coin box, card reader and the checks of the cabinet's computer. Without a network the original skips or closes those screens too.

**Dead code:** nothing in the original reaches 288 functions of the game (`reach.py`): a movie demo, a model library (`CMw*`), parts of the test menu.

`used.csv` lists every function in our EXE that is not a proven match: `equivalent` ones, the ones that `port/` replaces with the reason, and matched ones whose code differs in our EXE.

## Floating-point precision

The game calculates with 24 bits. Use the x87 control word `0x007F` in the emulator.

- The runtime sets 53 bits once at the start (`0051B967`). Then `00458C10` creates the Direct3D device on the thread that also runs the main loop, without `D3DCREATE_FPU_PRESERVE`: the flags are `0x44`, because a callback at `0x7F25B8` adds the one for many threads. Direct3D 9 then sets the unit to 24 bits. Measured with a small program: `0x40` and `0x44` change the control word from `027F` to `007F`, `0x42` leaves it alone.
- Ordinary SSE arithmetic of single precision gives the same results. But where a function returns a float, our compiler goes on calculating on the x87 unit, so our EXE has to set 24 bits too (`port/flow/screen.cpp`). Without that, timers and moves of the menus differ in the last digits.
- `pow` at 24 bits differs from ours in the last digit in 120 of 3,000 values. It is used only for pictures: the slide of the song list, camera zoom, a broken piece of the gauge. `sin`, `cos`, `atan2` and `log10` are the same bit for bit.
- Open: which thread, and so which precision, loads charts.

## Judging and scoring

Source: `judge.*`, `score.*`, `notes.cpp`, `state.cpp`. The guide `docs/guide/judging.md` explains the rules.

- `006401E0` runs judge and score once per 1/60 s of song time, with `time = int(frame * 16.6667)`, and catches up when a frame is late.
- Both boosters are judged separately against the lane's next open note. `Settle` then combines them. The second lane exists only for paired slides.
- **Windows** come from the active block of `system.cfg`: early and late 202, 168, 134 and 134 ms by difficulty, slides 34 ms wider on both sides. Presses up to 0.45 beats before a note count as a miss (`MarkMissTime`), but not for sustained notes (`DeleteMarkMissTime` in `debug.cfg`). `005EB210` also pulls that start back to the end of the note before.
- GREAT is never narrower than 32 ms. Free taps are silent for 200 ms after a judgement. Gaps of 250 ms end a scratch, 200 ms a beat. Ticks of sustained notes start after a quarter of the early window.
- A flick must be new in this frame, hold no direction older than 4 frames, and not have been down 2 frames earlier.
- Note times are whole ms. The end of a sustained note is `length in beats * (60000 / BPM) + time` and can have a fraction: 17 of 4,878 beat notes.

**Worth knowing,** all from matching code:

- When a note's window ends, the press in that same frame is used up by closing it. It does not reach the next note.
- One booster cannot hit in two consecutive frames.
- If a frame falls exactly on the whole ms of a beat note's fractional end, the unused booster is declared late first and the note is missed. No beat in the songs has such an end.
- The judge can treat the two boosters as two players for game kind 2, and nothing in the program ever writes 2.
- `005D4E70` sorts targets by indexing the list with lane numbers. It is harmless with two lanes.

**Values the original leaves unset.** The matching build keeps this. Our program uses the value shown.

| Where | What | Our value |
|---|---|---|
| `005D3320`, `005D35C0` | The stick index passed to the flick test. It only takes part in a comparison for "busy" | -1 |
| `0043C900` | `MarkState::resolved` | false |
| `005D4B80` | Free-tap flags, frame number and feedback fields until the first update | 0 |

## Charts, notes and hit audio

Source: `stage.*`, `reader.*`, `note.h`.

- `005ECC30` reads `data/stage/<name>.dat`, `_ext.dat` (second lane, cuts, prop values) and `_clip.dat` (visibility). `005EB210` then works out windows, item changes, sustain paths, flick directions and models. The files are big-endian.
- `005E8A00` is the only search for keys. Tempo, path, camera and the other tables use it.
- **The hit audio** is a file of its own (`_SHOT.wav`). `005D58D0` says for each lane whether it is muted. `00610FA0` ignores every lane but the first, so only that one opens and closes the hit audio.
- **How much a miss is heard depends on the song.** In song 843 Hard the hit file is 11.9 dB quieter than the music: missing every note mutes it for 92 % of the song, but the whole gets only 0.3 dB quieter. In 935 Hard it is 1.4 dB louder than the music, and the same loses 3.8 dB. Calculated from the files, not from speakers.
- The path of a chart can go on after its end. Two camera keys can have the same time (songs 23 and 99), then a blend towards them ends on the later one. Song 199 opens on a camera key that is not a number, 932 has one such moment.
- The sine table at `780030` holds constants of 7 digits, some off by one digit, so it is kept as numbers.

## Drawing

Source: `track`, `draw`, `scenery`, `model`, `avatar`, `sprite`, `hud`, `panel`, `renderers` and others.

- `006630B0` updates a frame: `0063F9E0` (clock, path, camera, matrices), then `006401E0` (judging, feedback). `00662F10` draws: `006449F0` background, `00648680` scenery, `0064DA90` track and notes, `00645120`, `00648D40` HUD.
- **The engine is a thin layer here.** The drawing code fetches the Direct3D 9 device (`00453120`) and calls it directly.
- The shader programs are texts in the original's data. `port/shader_compiler.cpp` compiles them with the compiler of Windows, in the place of D3DX.
- **Sprites:** one pool, two banks. Bank 0 is `effect/game/efcdata.dat`, bank 1 the skin's `effect.dat`. The effects list 16 pages, and the skin's first page overwrites the last of them (`005E1D40`), so loading 16 and then the skin is right.
- **Scenery has no textures.** Only avatars call `005DCE60`. A model of the scenery with a textured mesh is drawn without one.
- Loading models needs the Direct3D device (`005DBA50` makes buffers while loading).
- `00657CB0` counts hits by kind of note. It stops the button hints after ten.

## Game flow

Source: the files of the screens, such as `gametask`, `title`, `selectmusic`, `difficulty`, `result`. The guide `docs/guide/game.md` goes through a game.

- Everything is a task of the engine (`gw::GWTask`). A screen (`CSeqTaskBase`) goes through loading, loaded, running, ending and ended. What it does is a table of 88-byte commands, run by `CSeq_Base` (`006304B0`) beside a movie. `script.py` prints such a table.
- `CGameTask` (`00650E90`) starts one child per screen: 601 stamps, 602 event reward, 603 trophies, 604 customize, 605 kind of game, 606 matching, 608 song select, 609 difficulty, 610 the song, 611 result, 612 reward, 613 game over, 617 unlocks.
- **The song's clock counts frames.** Music that drifts from it is moved (`00640070`).
- The countdowns of the menus last 15.9 and 45.9 seconds, 16.6 and 46.6 with their opening. The last seconds beep every 60 frames.
- **Held buttons** repeat after 16 frames and then every 8 (`00455C80`).
- Song select reads its lists on a second thread and opens about 7,000 pictures there.
- One navigator line in ten uses the second `honey` version, chosen by the clock's seconds.
- The online check for recorders always says no. The message list shows the first ten only.
- **Settings files** (`config.cpp`): text, decimal and whole number of a value are kept separately, groups become `group.name`, a later value replaces an earlier one, `file[01-12].png` is expanded in tables, and a file with an unfinished text or comment is dropped. The loaders of the settings take a number however it is written, the staff roll asks for whole numbers.
- **Name entry:** entering nothing for 99 seconds returns to the title and makes no card. The question after the name starts at No. A name can have 8 letters.
- **Titles:** the conditions of 3,497 player titles are one small routine each (`005F7F20`). The reward screen uses them to find new ones.
- **Trophies:** the program only receives a total from the server and has no rule for earning them. The rewards are in `trophy_reword.cfg`, 46 of them from 10 to 1,000 trophies.
- `0058D780` gives the country, 0 for Japan and -1 for unknown.
- `ScoreRule::alternate` is a tournament mode. The movie labels it switches say `taikai`.
- Switch 18 is the vibration, not the headphones. The volume code (`006336A0`) asks switch 17.
- At the end of a song the lamps' `PlayClear()` runs when the last note was a MISS, `PlayFail()` when it was hit.
- If one of seven developers' settings is not 0 (`ShowVersion`, `DebugVar` and others, see `game.h`), the original's main step draws a sign and reports cabinet errors that do not exist, at random. A lead from Ghidra, not checked.

## Boot, main loop and end

`test_frame.py` runs one pass of the original's main loop in the emulator and compares the order with ours: **read the devices, tasks (`Update`), history of the buttons, lamps, card reader, step of the program, scene, tasks (`Draw`), limiter and display.**

- **A task sees the buttons that were read in the frame before.** `CInputManager::Update` (`00659920`) is called by the step of the program (`00638EC0`), which comes after the tasks. The song's own correction is `inputDelay` of `system.cfg`, which Taito set for this order.
- Start (`0063C360`, `0063CD60`, `0063C860`): random numbers, the four settings files, device, renderers, fonts, movies, talker, delays; then sounds, the tasks `CLoopFirstTask` (priority 100), `CLoopLastTask` (2000) and `CNesysCommTask` (900), settings, volumes, songs, guide voices, item pictures and balloon; then `CCommon2DTask` (800), `CCommon3DTask` (700), the session, head and foot, `CGameTotalTask` (200).

## Movies

The menus are movies (`.rvb` with pictures in `.mtx`). `port/anim_*` is our own player for them, written after the original's library (`004CE000`-`00504B8E`) and compared with it. It is not decompiled source.

- All 183 movie files of 4.71 and 4.74 were read element by element: clips, frames, places, shapes with straight edges, fills with a picture or a color, texts, fonts, scripts. There is no curve, motion blur, morph, button or sound. The player refuses a file with anything it does not know.
- A place that the game sets on a clip (`004DAD10`, `004D3210`) is added to the timeline's and stays.
- New clips get their first frame at once (`004D7240`, `004DE240`, `004DC310`), nested ones too, without running their scripts. Clips that the game attached survive a jump back (`004D1790`).
- Paths given by the game start below the movie's root (`004DA650`), those in scripts at the clip itself (`004DA550`). Names of labels are compared exactly (`0040CE30`).
- Pictures on whole pixels are drawn without smoothing (`004F0C20`, `004E2D50`), fills with their own scale with it (`004D6C10`), letters as the picture before them.
- Frames missing in a file repeat the script and labels of the frame before (`004CEC70`, `004CF7B0`).
- A shape without a start point reads a stack variable that was never set (`004DF0D0`). Ours begins at 0, 0.

## Errors of the original

Our program avoids these where they could crash it, the matching build keeps them. `PORT_FILES` marks the places in the source.

- `005E8870` reads past its last key. `006401E0` reads the path entry before the first in the exact first ms of a hold. `00640070` reads the note time before an empty lane.
- `005DC130` leaves the number of roots unset for a model without joints. `005DDE60` clears joints by group number, which can write past the end.
- The name of the song given to `CLoaderStage` is a local array that is gone when it is read in later frames (`006629A0`, `0063E4C0`).
- The random pick of song select can write past its 1,024 entries. A tab without any row loops for ever (`005AA1D0`). No tab of the real songs is empty.
- The program ends its tasks without waiting for the thread that reads the song list (`005AED70`), so quitting then uses freed memory.
- It waits for ever when a song's music is missing or not a sound (`006630B0`), and reads a missing chart through a null pointer. A chart that is cut short is read on behind its end.
- The settings reader adds values for ever at a stray `}`, and reads in front of its buffer for a path that climbs above the top folder (`0044F340`). The game's files have neither.
- `005DF7A0` has a sign error that is kept: its absolute value macro lacks brackets.
- The navigator's voice can get stuck until the next line that does not interrupt: a line without a file, stopped in the one frame before the voice task's next update. Read from the code, not seen.
- The original presses the space bar at every song against the screen saver (`00663D2B`). Ours asks Windows to keep the display on.

## What our program does differently

Everything else runs in the original's order with the original's code.

| Original | Here | Reason |
|---|---|---|
| Dongle, encrypted files, checks of the cabinet's computer (`006313C0`, `006312E0`, `0062E810`) | left out | Boundary of this project |
| Coin box, operator's switches, motors, amplifier, lamps, battery memory | left out, the settings are fixed: free play, 3 songs, volume 100 | No such hardware. The factory's settings are 1 coin and 2 songs (`0044BC20`) |
| Card server, network threads, linked cabinets (`00591D40`, `0059E640`, `0055ECF0`) | answered in `port/flow` | Offline. One local card, a file |
| What the server decided | a new card owns everything, is stored at once and gets the welcome: first play free, 20,000 coins, three of item 1. A cleared chart counts as one trophy | No server. The trophy rule is ours |
| The original waits up to 30 seconds for a card | it is found after 1.5 seconds | No reader |
| A song whose files are missing | is not offered | The original's server never opened those. 25 songs of the list have no files in the 4.71 data |
| Every `*.cfg` is read at the start (`0044F320`) | each file when it is first asked for | Quicker start, the same contents |
| Screens for errors of display, coins and network | left out. Missing files are reported in a window | Nothing to report |
| Exclusive full screen, waits with `Sleep` for 60 pictures a second (`0045B490`) | a window or a full window, 60 frames a second from the processor's clock | Any monitor. The game counts frames, so the speed is the same |
| Skips a frame while the window is suspended (`0045AD10`) | goes on | A cabinet's window is never minimized |
| Random numbers start from the network address | from the time | No network card is asked |
| Ends the program first and the tasks last (`0063C5B0`) | tasks first, and it waits for the song list's thread | See the errors above |

- **Our EXE does not have the original's class layouts.** Today's library containers are smaller. Only the matching build has the original sizes. It is still Win32 only, because `avatar`, `common2d`, `custom` and `result` keep pointers in `int`.
- **Text:** the song list is UTF-8 and is converted to code page 932 on every Windows.

## How it is proven

`match.py` compares our source, compiled with the original's compiler, with the original: every byte of each function, the meaning of every address in it, its exception cleanup, and the variables and tables it uses. The exit code is 1 as long as one function does not match.

- **Can it be fooled?** `test_match.py` puts 19 mistakes into a copy of the source and changes a bit in each function: all are reported. Not checked is the size of arrays that start empty, except where startup code fills them.
- **Tables filled in at startup,** such as the scripts of the screens: `test_tables.py` runs the startup code of both programs and compares them.
- **Library templates and inline functions:** `shared.py` follows the calls of every matched function and compares each copy with ours, address by address. It also shows that nothing the game code needs is left out. The C library is Microsoft's own, byte for byte, except `0051BB86` (part of `atof`), another edition than the kit's.
- **Functions that do not match** are run in an emulator beside ours, with the same input:

| Function | Why it does not match | Proof |
|---|---|---|
| `005D68E0` `Judge::Update` | Matches up to its debug overlay, which is off | `test_whole.py`: whole songs with imperfect input. Every field agrees in every frame, inside our EXE too (`--arcade`) |
| `0062AE50`, light patterns | The order of one addition | `test_lamps.py` |
| `0057A580`, a developers' stopwatch | One other register | `test_profile.py` |
| `00409F40`, `00425A10`, `00428BD0`, `std::string::append` | The linker wrote the number -1 where ours reads the constant | `test_append.py` |
| The settings reader | Optimized with the whole program in view | `test_config.py`: the game's files and thousands of made-up ones |

- **Beyond the bytes:** some matched code is also compared in the emulator as today's compiler builds it, because another compiler could change what it does: `test_stage.py` (every chart), `test_select.py`, `test_credit.py`, `test_settings.py`, `test_movies.py`, `test_buttons.py`, `test_frame.py`.
- Each of these tests has a control: a changed constant or a spoiled file that it must notice.
- **The whole program:** `test_arcade.py` plays through every screen, with damaged files and cards. `test_tour.py` loads and starts every chart. `run_wild.py` is a player who presses anything for hours: 198 games in a row without a fault, memory stays at about 200 MB, the clock within 2 ms and the music within 23 ms.

**Not proven:** no picture has been compared with a real cabinet. Two players, a sound device that goes away, and days of running were not tried.

## Data

- The song list has 898 songs and 2,867 charts. The 4.71 data has the files of 873 of them, with the update to 4.74 all are there. `port/index474.inc` names the expected version of every file.
- `_ext.dat`, `_clip.dat`, models and pictures are optional in the original too. Three charts (`invgene`) name a motion without a name beside a real one, which is harmless.
- Two files of a known copy of the game have one wrong bit each: `bgm_b-639_aruiwa_x_SHOT.wav` and `bgm_b-708_msmagic_BGM.wav`. With the update folder set, the game says so when such a song is started.
- **Voices of the two fairies:** LINKA(Fairy) is navigator 103 (`linka10th`), YUME(Fairy) 104 (`yume10th`). Confirming a navigator plays the line `customize_10`, in region 1 `customize_11` (`005C5050`). Our program runs as region 2, where both speak. The 4.71 list lacks `en_navi_yume10th_customize_11`, which the 4.74 list has.

## Versions after 4.71

There is no executable of a later version here. The songs of 4.74 run under the rules of 4.71. From a summary of the official patch notes, not checked:

| Version | Released | Changes |
|---|---|---|
| 4.72 | 2022-03-23 | Arcaea collaboration, songs, campaign rewards |
| 4.73 | 2022-06-29 | Touhou arrangements, unlock campaign |
| 4.74 | 2022-10-12 | Two Vocaloid songs, event rewards, one-time NESiCA data migration and renaming, missing selection voices of Linka (Fairy) and Yume (Fairy) |
| 4.75 | 2024-04-01 | Last, offline revision after the servers closed. Some licensed songs removed, customization changed |

They name no change to timing, judging, scoring, input, camera or difficulty.

## Misleading names

Working names that turned out to be wrong. They stay until somebody renames them. Their descriptions say what they really are.

| Name | What it is |
|---|---|
| `Judge::Resolve(lowest)` | True takes the best grade |
| `Note::bright` | The target flies to the path |
| `ScoreState::brokenChain`, `brokenAt` | Any change of the chain |
| `CGameData::controllers` | Kind of game |
| `HasHeadphones`, `SWITCH_HEADPHONE` | Vibration switched on |
| `SpeaksAbroad` | The navigator has lines in this region |
| `CheckDevice` (`00568550`) | Loads the item pictures again |
| `StartResult` in `gametotal.h` | The two names are exchanged |
| `CameraKey::parallel`, `ViewPoint::parallel` | Perspective |
| `Prop::instanced`, `MakeInstances` | Drawn as edges |
| `EventInfo::beginTime`, `end` | Exchanged: close date, open time |
| `Avatars()`, `CTuneGameParamManager::Find` | The whole catalog, an avatar |
| `GWResource::Unknown`, `GWTask::Remove` | Releases, pauses |
| `CInputDevice::demo` | Endurance test |
| `Sprite::models`, `SetModels` | Textures |
| `IPanel_Credit::ShowFor`, `HideFor` | Hides and shows after a wait |
| `LightClock::SongTime` | Length of a beat |
| `CNesysCommTask::KeysFor` | Keys that playing the song gives |

**Requests to the card server,** by the class names in the RTTI: `RequestCardUpdate` (`00628080`) is `ProcessCardLock`, `RequestCardReissue` (`00628180`) is `ProcessCardUpdate`, `RequestCardUnlock` (`00628290`) is `ProcessCardReissue`, `RequestCardLock` (`006286C0`) is `ProcessCardUnlock`.

## Compiler source

Microsoft offered the compiler for free as "Microsoft Visual C++ Compiler for Python 2.7": `VCForPython27.msi`, 87,891,968 bytes, SHA-1 `7800d037ba962f288f9b952001106d35ef57befe`. The download page is gone, the Internet Archive has the file under Microsoft's own address. Check hash and signature, then unpack it without installing:

```powershell
msiexec /a VCForPython27.msi /qn TARGETDIR=<this folder>\build\vc9\unpacked
```

`match.py` expects `build/vc9/unpacked/Microsoft/Visual C++ for Python/9.0`.
