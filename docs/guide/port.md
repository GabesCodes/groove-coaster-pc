# Around the game {#mainpage}

Everything that is not decompiled: what replaces the cabinet, the tests and the tools. The decompiled game has [its own part of this site](../index.html).

## The programs

| Program | Made from | What it is |
|---|---|---|
| `Play.exe` | `port/launcher.cpp` | PC launcher with folder checks, presets, audio, picture, gameplay and controller settings. Reads the same pc.ini as the game. See also `port/launcher/` and `port/mapper_session.hpp` |
| `Controls.exe` | `port/mapper.cpp`, `port/mapper.hpp` | Standalone test target for the controller mapper. The PC launcher includes the mapper. It only writes `controls.ini`, which the game reads when it starts |
| `gc471_arcade.exe` | `decomp/src` and `port` | The game, from the title to game over |
| `gc471_pc.exe` | the same, with `port/pc` | The PC edition. What it changes in the game stands between `#ifdef PC_EDITION`, and never in a file that runs during a song |
| `anim_view.exe` | `port/anim_view.cpp` | A tool that plays the movies of the menus without the game |
| `Delays.exe` | `port/delays.cpp` | A tool that measures how late sound and picture are, on the game's ways and on newer ones of Windows. Build the target `delays` |

## The folders

| Folder | Contents |
|---|---|
| `port/flow` | What the game asks of its cabinet: window, input, files, card, network, coins. Begin with `main.cpp` and `flow.hpp` |
| `port/pc` | What the PC edition adds: Free Play (`free_play.hpp`), favorites (`favorites.hpp`), signs with both sticks (`sticks.hpp`), the cards and texts it puts into the menus (`cards.hpp`), menus of its own (`pages.hpp`, drawn by `paint.hpp`) with options (`choices.hpp`), timing (`timing.hpp`) a song finder (`finder.hpp`), the records page (`records.hpp`) missions (`missions.hpp`) and courses (`courses.hpp`), pause and restart (`song.hpp`), the quick start (`quick.hpp`), a sharper and smoother picture (`display.hpp`, `tape.hpp`), what stands beside the picture in a wide window (`sides.hpp`), previews that do not halt the song list (`preview.hpp`), and what it keeps beside the card (`store.hpp`) |
| `port` | The movie player for the menus (`anim_*`), the compiler for shaders, controllers (`devices.hpp`), and where the game data is on the disk (`library.hpp`) |
| `decomp/tests` | Tests that run the original's functions in an emulator beside ours, and a Direct3D 9 in software for pictures without a display |
| `decomp/tools` | Comparison with the original, tables, packaging, and this documentation |

## How the PC edition holds a song

A song counts frames: its clock is the number of frames that ran, and its music follows that clock. So a pause needs nothing in the song. `port/flow/main.cpp` stops calling the game's tasks, `hold.hpp` stops every clock the game can ask and the sound buffers, and shows the last picture with a menu over it. Then all of it goes on at the same frame and the same sample.

"Restart" frees the song and starts it again with the game's own two functions. Leaving a song closes its screen, which the game does itself when it is told to end. `song.hpp` then gives back what choosing the song has already cost.

**Back from the settings of a song** (`wayback.hpp`). The arcade's screen for difficulty and items only reads the sticks and buttons, and only the song follows it. Here Esc, Start or both sticks apart end it like a course that is stopped: `Choose()` returns, `Finish()` takes neither choices nor item, and `credit.cpp` goes on with the song list, which opens at that song. So no new way through the program was needed. A single stick waits four frames before it turns the tab, as in the song list. Courses and matches keep their own ways out. The guide at the bottom gets a fourth picture, "Back", in `addBackGuide()` of `cards.cpp`: the word is the game's, from a guide that no screen here uses, and both sticks are the one of "Toggle setting", cut into its two halves. `layout.cpp` has the places for a wide window. `test_back.py` has the arcade program as its control.

**Shortcuts.** `port/shortcuts.hpp` has what a shortcut is, how `controls.ini` writes it, and the class that sees them, for the game and for the launcher alike. `Watcher` gets the ten switches of the boosters and is asked for all other buttons, once a frame:

- **In a song nothing is changed.** There the game calls `flow::readControls()`, which has the arcade program's machine code, and the watcher only looks on. Combinations of the boosters alone do not count then. `test_shortcuts.py` plays the same songs with and without shortcuts and compares every frame of judge and score.
- **In a menu** the switches go through the watcher first (`readWithShortcuts()` in `port/pc/shortcuts.cpp`). What belongs to a complete combination is kept away from the game until it is let go. A control that is a part of one waits up to five frames for the others, and is given to the game a little later when they do not come. All other controls are never delayed.
- A button that is a shortcut and also begins a longer one counts when it is let go.
- Both sticks together and apart, the usual signs, are left to `sticks.hpp` as before, unless the player has changed them.

**Timing.** The cabinet has two settings in `system.cfg`: `JudgTimeOffset`, the judge's clock against the song, and `GameTimeOffset`, the music against the song. The calibration changes these two. With both delays at 0 they have the cabinet's values. `test_late.py` shows what it does: a player who is 100 ms late, with a delay of 100 ms, gets the same score, gauge, chain and grades as one who is punctual.

## How the PC edition draws more

The game draws 60 pictures a second of 720x1280 pixels and counts its time by them. That stays. `tape.hpp` stands between the game and Direct3D and notes each draw call with everything that it depends on. `display.hpp` draws the notes again.

- **Sharper:** on a target two or three times as large. Lines keep their thickness: they are drawn at each of the smaller pixels, and the stencil lets each pixel of a call count once. Pictures of the game are not larger than before, so art and text gain little, tracks and scenery a lot.
- **Smoother:** once for each picture of the monitor. Every matrix and corner is moved on from this frame by the part of the way that it went since the last one, to the moment at which the picture will be seen. So nothing is shown later than before, which mixing two known frames would do. Something only moves on when it has moved the same way for two frames, or nearly: a jump, a cut or a new thing stays where it is until the next frame.

The game's frames go first. Pictures fill the time between them, and one that would be wanted during a frame is drawn just before it. A graphics card that is too slow gets fewer pixels, and at last 60 pictures again. If a call fails, the log says so and the game's own picture is shown.

`test_picture.py` proves the parts: drawn again for the same moment and size, a frame is identical to the game's own picture.

## How the PC edition fills a wide window

`wide.hpp` makes one picture for the whole window. The game's own picture is put on top of it, at the same place and in the same size as without it, pixel for pixel. The game's camera, its screen size and its functions stay as they are, and nothing asks a song to draw twice.

**Beside a song** `beside.hpp` draws what the chart has there anyway, seen by the song's camera with a wider angle:

- **Colors:** `tape.hpp` finds the background by the matrix that the song sets before it draws one. The colors at the edge of the screen go on to the side.
- **Patterns:** the noted calls again. All patterns lie around the middle of the screen. What would end within sight fades out behind the corners of the game's screen, and the rays of pattern 6 go on.
- **Models:** the game leaves out what is not on its screen, before anything can be noted. So they are drawn from the chart, with the game's own functions for a model's place and color, which only depend on the time. A model that lies along the route is only shown once the player has passed it: hardly any chart has one, but it would tell where the route goes.
- **Sparks:** the same ones, and copies of them further outside, because the game only starts them on its own screen.
- **Calm:** the picture gets a little darker to the edges of the window. Flashes of the whole screen are not as bright there.

Track, notes, avatar, hits, effects and display are never drawn beside the game. `test_widescreen.py` compares every pixel of the game's picture with the one without all this, and what is beside it with the same moment played without a touch. While a song is held, its sides stand still.

**Menus** are not drawn on top. `menus.hpp` notes the clips of each movie with their paths while the game draws its screens as always, and the draw calls that come from the game itself. Then `paintMenus()` draws the same things a second time, each at the place that `layout.hpp` gives it. So a list scrolls, a tab changes and a jacket appears in the same frame as on the game's screen, with the same buttons and sounds. Texts of the movies are drawn anew in the size of the window's pixels.

- Song list, difficulty with items, skins and sounds, and the result have an arrangement of their own, in units of which the window is 1280 high. It was designed for 3440 x 1440 and closes up to 5:4.
- Header, footer, the hints about the boosters and the navigator are at the same places in all menus.
- Any other screen of the game is in the middle, larger, with its bands across the window.
- In a window that is narrower than 5:4 the menus look as in the game, with its colors and stripes to both sides.
- `jacket.hpp` is the one place that says which picture a jacket is.
- The log tells at the end what the game has shown and the arrangement has not, and "no place for a picture" when the game draws one that the arrangement does not know. `test_widescreen.py --menus` compares the first with the short list of things that are left out on purpose, and allows none of the second.

**The PC edition's own pages** keep their size. Their header, colors and footer go on to the sides, and the navigator stands at the edge of the window. A page may have a layout for a wide window instead: `Page::panes()` says which parts it has, where they stand and, as a text, what each of them shows. A part is drawn with GDI+ at the size of the window's pixels, and only when nothing of the same size showed the same before. So a list that moves on draws one new line and moves the others. The song finder and the pages of a Link Play room have such a layout; `drawParts()` in `wide.cpp` shows it. Loading, and the page before a song, go on with the outermost pixels of the picture.

## Practice

A part of a song again and again. `practice.hpp` has the rounds, `skim.cpp` the page on which the player sets his part, and `jump.hpp` moves a song to another place. Nothing of this runs in a song that is not practiced.

**Going to another place.** Camera, track, scenery and notes only depend on the song's time, so the game can draw any moment at once. What remembers something is set to what it would be there: all notes are opened again, and those before the place count as hit; chain, points and gauge begin anew; the history of the switches is emptied, because the game adds to what it has noted under the same number of a frame; and the avatar's trail, the sprites, the sparks and the music go along. Then the game's own step goes on from there. That takes about a tenth of a millisecond, so while the player skims every frame can be another place, and the page lies over the real song (`Page::overSong()`).

**A round.** The game plays the beats before the part by itself, with the switch that its tutorial has for that. When the player can hit his first note, he takes over. Notes before the part that are still open then are hit at their time. The judge is never touched while he plays. Behind the last note of the part, when all grades are known, sound and picture go for eight frames, and the next round begins.

**Nothing counts.** A song only gets to a result shortly behind the last frame that practice may reach. What a song changes on the card while it runs, the counts of notes hit, is taken back in every frame. The rest goes the way of a song that the player leaves: the item comes back, and the song list follows. "Play the whole song" frees the song and loads it again, so nothing of practice is left in it.

A part is kept as `practice.<song>-<difficulty>` in `pc.ini`, in milliseconds. `practice.lead` is the number of beats before it: 0 to 3 for 2, 4, 8 or 16.

`test_practice.py` gives the game the same switches in the same frames, once in a whole song and once in practice: every note of the part has to get the same grade at the same time, in every round. For tests: `test.song` has the song list take a chart, `test.practice=1` practices it, `test.part` has the log tell how a part of a whole song went, and `test.input` is a file with the switches of each frame.

## Several cards, and songs to be earned

**A card is a folder.** The first one is the folder of the profile, as ever, so nothing moves and older builds find it. Any other one is `cards/<number>` in it. `card.use` in `pc.ini` says which one the next start takes, and only Play.exe changes it (`launcher/cards.hpp`): in the running game the card is read once. A folder without `arcade.sav` is a new card, for which the game asks a name. `store.cpp` puts what belongs to one card into `card.ini` beside it. For the first card the missions, the results of courses and the last place stay in `pc.ini`.

**Earning songs** (`keys.hpp`) leaves the original's rules alone that the port otherwise overrules: `OpenSongs()` gives all songs, `OpenExtras()` all Extra charts and levels. With `card.earn` the 49 songs with a price below 0 are not given, and `OpenExtras()` does nothing, so `CNesysCommTask::ListSongs()` decides. The shop with its prices was on the server. Ours is the song finder with the locked songs (`FOR_KEY` in `finder.cpp`), which asks for the key beside the jacket, and its rule is our own: three finished songs give a key, a key opens a song. The opened songs are in `card.ini`, not only on the card, because the arcade program opens everything on a card that it reads. Ready-made courses and matches can have locked songs, because they are the same for everybody.

## Settings files

`pc.ini` and the `card.ini` of each card are read at the start and written at every change (`store.cpp`).

- **Only the changed setting is written.** The file is read again just before, so what Play.exe has changed meanwhile stays, such as the card for the next time. In the running game it counts from the next start.
- **A file that cannot be opened** is waited for, two seconds at most. After that nothing is written into it in this session, and the player is told.
- **A file without any setting**, as after a power cut, is kept as `.damaged`, and the copy from the last good start (`.bak`) takes its place.
- **One game for a profile.** A mutex with the folder in its name keeps a second one from starting, because both would write the whole card.

## Custom songs

Songs that players have made, one file each: `.gcsong`, a ZIP that `port/custom/package.hpp` describes.

**In the game** (`ownsongs.cpp`). At the start every file in `CustomSongs` is checked and locked. The songs get rows at the end of the game's list, in memory, with numbers that only count until the game ends. When the game asks for one of their files, which have names that no file of the game has, `readOwnFile()` makes it. Everything else of the game stays as it is.

**The check** (`port/custom/check.hpp`) is what stands between a stranger's file and the original's loaders, which trust their charts. It reads a chart as `StageData::Load()` does, and refuses what would write or read where it must not. Where the game works something out, the check does the same with the same kind of numbers: `Route::points()` follows `CollectPath()`, which has room for 1,536 points, and `keyAt()` follows `KeyIndex()`, because of two keys at the same time the game may take either. Motions of a model are refused, since the game does not ask whether the model has those joints. So are all kinds of notes but the nine of the arcade's own charts: for 11 to 14 the game works out the end only after it has used it. Whoever allows something new here has to read first what the game does with it. Music that cannot be read is silence, and the log says why.

**Apart from the arcade's songs.** Their scores are in `custom.sav` beside the card, by the song's own id and the sum of its chart. They have a folder of their own in the song list (`ownlist.hpp`, `FolderOf()`), and no draw takes them. They unlock nothing: see `isOwn()` in `result.cpp`, and `earnWithoutOwn()` in `keys.cpp` for cards that earn their songs. They count for no mission, trophy, title or coin, and are not in courses and Link Play, where their numbers would mean another song to everybody.

**The editor** (`port/editor.cpp`, `port/editor/`) writes these files. Its picture is a hidden copy of the real game (`--live`, `live.cpp`) that shows any moment of a chart through shared memory. What is unsaved goes into `MySongs\recovery` every two minutes, a file for each editor, and only the player's choice takes one away that was left over. `Editor.exe --mcp` lets a program of the same Windows user work in it: `mcp.hpp` has the protocol and the pipe, `agent.hpp` the tools. Such a program can only name files on this computer, and the first time it saves over a file that it has opened, the old one stays as `.bak`.

`test_custom.py` has all of it: random, damaged and harmful songs, the editor by a script, an AI program, and a robot that plays what was made.

## Finding a song

`finder.cpp` is one page for three purposes: the song list goes to the song, a room gets it for its queue, or a course gets a song and a difficulty. `openFinder()` and `openPicker()` open it. Each purpose keeps its own letters, choices and song for the next time, those of a room as long as the player is in it.

Jackets come from `cast.cpp`. Another thread reads them, the newest wish first, and until one is there a note stands in its place, so the list never waits for the disk. Small ones are kept for 420 songs. The large one is that of the player's HD pack, if it is used.

`test_finder.py` walks through all of it, also as a guest, with nothing found, with two favorites, and looks at pictures in windows of five shapes.

## HD pictures for the menus

A player may put a folder `HD` beside `Play.exe`. Its pictures then take the place of the game's own in the menus: jackets, lettering of the songs, navigators, avatars, the graphics of the menus themselves, and the titles of the player. Without the folder, or with Options > HD artwork on Original as at first, nothing of this is there, and the pictures of the menus are the same in every pixel as before. The files of the game are never changed, and a song never shows an HD picture.

**A pack.** Each category is a folder with an `index.tsv`: `jackets`, `typography`, `navigators`, `avatars`, `menus`, `titles`. Any of them may be missing. Every line is a picture that replaces a rectangle of one file of the game, with a mark that is worked out from that file's content. So there is one format, one loader and one cache for all, and a picture for another version of a file is not used. `decomp/tools/hd_pack.py` describes the format and makes a pack from prepared artwork. It compares each picture with the file of the game first and copies the files as they are.

**How a picture gets on the screen**

1. The code that loads files and makes textures knows nothing of HD pictures, because songs use it too. When the menus are about to draw a texture for the first time, `hdSourceOf()` works out the mark of its pixels and looks for it in the index. The answer is kept with the texture as private data of Direct3D, so no other texture can be mistaken for it.
2. The menus are drawn a second time in the window's own size, as for a wide window (`menus.hpp`). In a window that is not wide, HD pictures switch that on too: everything has the place that the game gives it, only sharper. On the game's own 720 x 1280 pixels nothing better could be seen.
3. `playAt()` asks `findHd()` for every rectangle that it draws. If the picture is there, it is drawn at the same place, with the same color, alpha and blending. If not, the game's own is, and the other one is asked for. So nothing waits, and nothing of the last song is ever shown for the next one.
4. The game draws most pictures pixel by pixel and aims at the edge between two pixels. `playBetter()` works out which pixel is hit, and aims at the middle of it.

**The cache.** One thread reads PNG files, checks them, and makes the smaller levels. `hdFrame()` uploads at most 4 MB a frame and hands over what the last picture needed, the most urgent first: what is seen, then the songs near the chosen one. Requests that are no longer needed are gone with the next frame. All textures together stay below a budget, 192 MB or what the player chooses. What was not seen for the longest time is freed first, and what is seen never. If there is no room, the game's own picture stays. Levels that are larger than a window can show are not loaded, but never fewer than the game's own picture has. So a jacket of 1024 pixels takes 1.3 MB in a window with 1080 rows. In a song the thread rests.

**Navigators.** Fifteen have eyes and a mouth that the game draws over them. Which ones is read from the calls that draw them, so speaking and blinking stay as they are. A pack has a finished piece for each pair. It is drawn in the place of that part of the figure and not over it. All pieces are loaded before the first is shown. The thread keeps the part of the figure around the last face for the next one. What it keeps is known by the reading of the pack, the line and the part, never by the name of the file, because a player can put another pack in the place of this one and reload it.

**Graphics of the menus.** Most of them are pictures inside the movies of the menus. The renderer of the movies belongs to the songs as well, so nothing in it is changed, and `test_pc.py` looks after that. It draws through `quietDevice()`, a device of ours. When it is about to draw triangles with a picture of a movie, `hd_movies.cpp` exchanges the texture and draws the same triangles: places, colors, masks, blending and order are what the renderer has worked out, and places in a picture go from 0 to 1 whatever its size. Which texture is which picture the renderer tells itself: it draws a triangle without a size with each, and the device takes the texture and draws nothing. Whether a line of the pack is about a picture is decided by the movie, its number, its size and the checksum of all of its pixels, as the movie has them now. So what `cards.cpp` has painted anew or added stays as it is. At most 1.5 MB of pictures are compared before a movie is drawn, the rest waits for the next frame.

The other ones are sheets of their own: names of folders, items, skins, sounds, and the heads of the navigators. They go through `playAt()`. Each rectangle that the game draws becomes a texture of its own, so that nothing of its neighbor in the sheet shows at the edges, however small it is seen. Pictures with the same name in the index are a group and are shown together or not at all: the four frames of the preview of a skin, and the seven letters of GAME OVER.

All of this category has smaller levels, also what is drawn pixel by pixel. Those pictures are seen smaller than they are, move and change their size, and a pixel that is picked instead of averaged would flicker. The small jackets on a folder are smooth in any case.

**Titles of the player.** Each is a file of its own, `data/2d_boost/title/<name>.dds`, and is replaced as a whole, with the transparent part at its right. They go through `playAt()` too: the list, the chosen one beside it, the tab with three quarters of the size, the start screen and the rewards. Like the graphics of the menus they always have smaller levels, because three quarters of a size would drop whole rows of a pixel picture. Only what is on the screen is read, never all: the 5,613 of a full pack would take 2.7 GB. Songs may ask for a title as well, but they do not draw through `playAt()`, and the texture of the game stays what it is. A few titles look different in the update with the 4.74 songs, and the game shows those of 4.71. A pack may have pictures for the others: the mark tells them apart, so they are not drawn over the wrong one.

**Another category** needs a name and the folder of its originals in `kKinds`, a name in `HdCategory`, and a line on the page in `choices.cpp`. Anything that the menus draw through `playAt()` works then.

**What stays the game's own:** the movies that a pack does not know, and whatever `cards.cpp` has painted or added, such as the cards of Free Play and Options; the small jacket on the reward screen; the lines of the song list use the lettering of the large title, because that is what the game draws, so the part of 314 x 34 pixels in a pack is not needed; the figure on the PC edition's pages in a window that is not wide, which is painted into the page; and everything in songs.

**Avatars in songs** are left out on purpose, although packs may have their sprites one day. The hard rule for songs would have to be lifted by the owner for exactly that. Then the place is `play()` and `playWide()` in `tape.cpp`, at calls of `PART_FRONT` whose texture has a mark, and never the game's own drawing. `test_whole.py` would have to stay as it is, and `test_widescreen.py --songs` would need a pack that looks like the original, as `test_hd.py` makes one.

`test_hd.py` makes a pack out of the game's own files, so the menus have to look the same with it. For tests, `hd.tell` writes to the log what is loaded, `hd.faces` and `hd.navigator` go through the navigators and all faces, `hd.drop` loses all textures again and again, `hd.reload` reads the pack again every so many frames, each time the next one of `hd.swap`, `hd.folder` names another folder for the pack, `hd.now` reads pictures at once, so that two runs show the same in the same frame, and `hd.parade` with `hd.movie` shows every picture of a movie page by page, also those that a game hardly ever shows. `test.from` leaves out the pictures before a frame, and with `test.goods=0` the player has no items, so that the game offers to sell them.

## How the PC edition brings sound and picture out faster

**Sound.** `speakers.cpp` has a `DirectSoundCreate8()` that the linker takes before that of Windows, so the game's sound code stays the same machine code. Its buffers are passed on to the real DirectSound, or mixed on a thread of their own for WASAPI, shared or exclusive. The game sets the music anew every 180 frames. A mixer that only works in steps would make a jump of each of those, so the music is put where it belongs at that very moment, and left alone when it is there already within 4 ms. `test_sound.py` compares the result with the file. When the loudspeakers go away, only the time is counted, so a song goes on.

**Picture.** `flip.cpp` hands each finished picture to DXGI, which shows it without the compositor of the desktop. That needs a device of Direct3D 9Ex, which has no memory managed by Windows: `flipMemory()` puts what the game wants there on the graphics card. With smooth motion a picture is handed over for the monitor's next one, because Windows goes back to the compositor when pictures come about as fast as the monitor without that. If one is still waiting then, the new one is left out: otherwise one would always wait, and all would be seen a picture later. Direct3D 9 has to be done with a picture before DXGI may touch it. If the graphics card needs more than a fifth of a second, the picture is left out and the last one stays, and nothing new is drawn into the shared place until the card is done. The log tells at the end how many went straight to the monitor, and how long they took. The driver decides there how long the rows of a texture are, so whoever writes into one has to use the `Pitch` of the lock. The original's `CFontTexture::Make()` did not, which is one of the few lines marked with `PORT_FILES`; `test_picture.py --rows` checks it. This part cannot run without a display. `Delays.exe` measures what both are worth on a computer.

## Link Play: friends beside a song

Friends play the same song on their own computers and see each other. They meet in a room, over the internet or on the local network. Without a room, recorded plays can stand in for them, for practice. `link.menu=0` in `pc.ini`, the switch in the options and in the launcher, takes Link Play out of the menus.

**The own song is not touched.** It is judged, timed and drawn as without friends. Nothing is drawn on its picture, and the running game never waits for anybody. Its picture keeps its size, unless the player chooses the even split and the window has no room for all in that size.

**A play is what the player presses.** The game reads ten switches once in each of its 60 frames a second, and the judge looks at them in the song's next frame. So the switches of every frame, with the chart, the item and the judge's delay, give the same song again. `plays.hpp` has the format: a head, then only the changes, about 100 bytes a second. Every 30 frames points, chain and a sum over the judge go along as a check. `recorder.hpp` writes it during a song, into `plays` in the profile, with `link.record=1` or while Link Play is on. Songs that the game's judge plays by itself are not kept. A live match is a play that is still arriving, and `PlayReader` already takes one in pieces.

**A copy of the game plays a friend.** For the split view the running game starts itself again with `--copy`: no window, no sound, no music file, no menus and a folder of its own, so it never opens the player's card. It goes straight into the song, stays ten frames (`link.behind`, 167 ms) behind the own song and works three frames ahead of that, so every frame has its picture in time. `copy.hpp` is the copy's side and `link.hpp` that of the running game. They share a piece of memory, `board.hpp`, in which every number has one writer. The copies belong to a job of Windows and have a lower priority: they end with the game, however it ends. When a copy hangs or dies, the friend's picture goes away after 90 frames, and the song goes on.

**Pictures go from program to program** (`handover.hpp`) as textures of the graphics card, with "Faster display" on. Otherwise they go through memory, with at most 720x1280 pixels. A picture is only looked at when the graphics card has finished it.

**Two views.** The split view shows a friend's whole picture. `arrange()` in `arrange.cpp` plans the places, in one of four layouts that the player chooses for each number of players (`link.layout2` to `link.layout4`), and for his own side (`link.side`). The rival view shows avatar, name, points and chain. All of that is in the stream, so it needs no copy.

`gc471_pc --watch <file>` plays one recorded play in the window, or all that a `.txt` file names.

`test_link.py` proves that a play gives the same judge and score in every frame, that wrong plays are noticed, that the own picture stays the same in every pixel, and what happens when a copy or the game ends. For tests: `link.files` names plays, divided by `|`, `link.wait` has the game wait for its copies so that pictures can be compared, `link.pixels` goes through memory in any case, `link.keep` keeps songs that were left, `link.trace` writes judge and score of every frame, `link.stall` stands still for 120 ms every so many frames, `link.blind` runs copies without pictures, `link.plays` is another folder for the plays, and `pace.hertz` stands in for a monitor.

### Rooms and the network

**Everybody connects to a relay, nobody to another player.** `relay.hpp` has its language, a few letters over a WebSocket, and the relay for a local network. That one runs on a thread inside the host's game, so there is no server to start, no account, and nothing to pay. The relay passes messages on and understands none of them. No service of anybody is needed, now or in ten years.

**A code of six letters names the room.** On a local network the guest's game asks all computers for the code, and only the game with that code answers with its port. So nobody types an address. When a game opens a room for the first time, Windows asks whether it may be reached from the network.

**On the internet the host's game is the relay too.** `router.cpp` asks the host's own router by UPnP to open TCP port 47147, only while there is a room. Where the router does not do that, the host forwards the port and types the address. The invitation has the addresses and the room's secret. The friends see the host's address; the relay tells nobody else's.

**Over the internet everything between the players is encrypted** (`seal.hpp`): AES-256-GCM with a key that only those with the invitation have. The relay drops connections that do not name the room within five seconds, and never keeps more than eight of them. The log has no address, no invitation and nothing of the chat, because players send it to others.

**The game never waits for the network.** `wire.hpp` has two threads that connect, listen, send and connect again. The main loop only takes what has arrived (`roomFrame()`). A lost player keeps his seat for a minute, and gets everything that he has missed when he is back.

**A match goes like a course with one song** (`room.hpp`). The host chooses the song, and all say that they are ready. Then the game's own screens follow, so everybody has his own difficulty, item and sounds. In the second before the song, in which the arcade game draws nothing, each game is held until all are there. Meanwhile the others measure how far the host's clock is from theirs. He then names a moment three seconds ahead by his clock, so all songs begin together, within some hundredths of a second, also when that message is late. After that nothing is held any more. In a match there is no pause and no restart; the key for the menu pressed twice leaves the song.

**During the song** the stream of the own play goes out ten times a second, 100 to 200 bytes each time at most. The recorder writes it a second time for this, with marks that say up to which frame everything is known (`livePlay()`). `feed()` in `link.cpp` hands it to the friend's copy and decides how far behind he is shown: 10 frames at least. When something is missing, his picture stands still and he is shown a little later from then on, up to 2.5 seconds. After some seconds with time to spare he comes closer again.

**What others send is not trusted.** Lengths, numbers and places are checked in one place (`Taker` in `numbers.hpp`, `hear()` in `room.cpp`), messages from another version are not read, and a play that makes no sense only ends the copy that plays it. Before a match the sums of the chart files are compared, and the play carries a sum of its chart too.

**Chat, stickers and queue** are in `panels.cpp` and `room.cpp`: beside the room in a window at least 1766 units wide (1280 are its height), else as tabs. The stickers, titles and avatars are the player's own files of the arcade game, read by `cast.cpp`. Only numbers go over the line. The host has the queue, and the others ask him to change it. Four texts or stickers a second are taken from a player, more are dropped.

**The result of a match** (`VersusPage`) comes before the arcade's own. Each game sends its points as soon as its result screen begins, and the page waits three seconds at most.

**A slow computer** first gets a simpler picture, as in any song. When a quarter of the frames is late three times in a row, friends are shown as points only, and `link.slow` remembers that.

**The pages** are in `lobby.cpp`. With `link.test=1`, "Call a test friend" starts a second game without a window, whose test player joins the room over the same connection as anybody else.

`test_room.py` plays whole matches between several games on one computer, with lag, lost packets, cut connections, over the internet with a stand-in for the router, games that are ended from outside, and a player who sends lies. For tests: `link.auto` has the test player go into a room by himself, `link.join`, `link.code` and `link.songs` say which one and what to play, `link.rounds` and `link.players` how many matches and players, `link.difficulty` his difficulty, `link.leave` the frame in which he leaves, `link.here` keeps all connections on this computer, `link.look` is another port to look for codes, `link.via` leads through a stand-in for a bad network, and `link.name` and `link.avatar` are what the others see.

## The status on Discord

`discord.cpp` tells the Discord program on the same computer what the player does, over the named pipe that it has for this. This part connects to nobody else. `watchDiscord()` looks ten times less often than there are frames, and leaves a note for a thread that does everything with the pipe, with a time limit for each piece. So neither a song nor a menu waits for Discord, also when that hangs.

Discord counts the seconds itself. It gets the moment in which the song would have begun if it had never been paused. During a pause there is no time, and afterwards that moment is later. Not more than one status goes out every four seconds, because Discord takes five in twenty.

The status stands under the name of an application that somebody has made at https://discord.com/developers/applications. Its number is `DiscordApplication` in `port/version.hpp`, and `discord.app` in `pc.ini` names another one. It is no secret.

`test_discord.py` has a stand-in for Discord and never asks the real one: `discord.pipe` is another name for the pipe.

**Covers** (`discord.covers`, off at first) are in `covers.cpp`. The game's own jackets are never published. When a song begins, a thread asks MusicBrainz for recordings with its title and artist, and the Cover Art Archive whether one of their release groups has a front. Only the fixed address of that front goes to Discord, which follows its redirect and loads the picture. The status goes out at once without a cover, and again when there is one.

- A wrong cover is worse than none. The title has to be the same, also without a last "(feat. ...)" or "(... ver.)", and one of the artists has to be the same as a whole name, not a part of one. Karaoke, cover versions, tributes and music boxes do not count, and a song without an artist is not asked for.
- Without a cover, in the menus and with the switch off, the picture is the front of the first soundtrack of Groove Coaster, `kIcon` in `discord.cpp`: the invader with headphones. It is in the same archive.
- A single comes before an album, and that before a compilation. Of 60 random songs 44 had a cover, all of releases with that very song. 7 of these were the same picture as the jacket, 13 the cover of a Groove Coaster soundtrack.
- `covers.tsv` in the profile keeps what was found, and for 30 days that there is none. A network or server that fails is never kept as "none". The same song is asked for again after a minute at the earliest.
- MusicBrainz wants one question a second at most and the name of the program. It is often busy (503) and says when to come again. The game asks ten more times and then gives up for a minute.
- Requests are asynchronous, so quitting, another song or the switch ends them at any moment. Answers have at most 1 MB and 15 seconds, and `port/json.hpp` reads them, which the launcher uses too.

`covers.server` in `pc.ini` names a stand-in for both servers, `http://127.0.0.1:<port>` and nothing else. `test_discord.py --covers` uses it.

## The Switch songs

An optional folder with songs, avatars and navigators of the Switch game. The player brings it, `Play.exe` names it in `GC_SWITCH_DIR`, and `port/pc/pack.cpp` reads it. Without the variable that file does nothing.

- **Files:** `locate()` in `port/flow/files.cpp` looks into the 4.71 data and the update first. What they have always wins. Names in the folder begin with `ww_`, apart from models and their textures, which are the same files in both games.
- **Lists:** the folder has `stage_param.dat`, `player.dat` and `navigator.dat` in the game's own format, with the new rows only. addPackRows() puts them behind the last row when the game reads its list, and the lines of `VoiceList.csv` as well. Ids begin at 1000. The game's songs end at 999.
- **All or nothing:** a list that is missing, too short or too long, an id of the game, or another `format` in `pack.ini` leaves out the whole folder. The log says why.
- **The card:** the game takes for granted that the chosen avatar exists, so a card with a new one would end the game without the folder. takePackOut() splits the card when it is stored. `arcade.sav` is byte by byte as long as without the folder and has the last choice among the game's own things. `switch.sav` has the records of the new songs, the choice with the folder, and the choice without it. If the latter differs from the card when it is read, the player has chosen something else in between, and that stays. Records of songs that the folder no longer has are kept.
- **Covers:** the sheets of this game have room for a cover of 196 pixels, the Switch has 336. So the folder also has each cover in full size, in `HD/jackets`, in the format of the HD packs and with an index of its own. The menus use them whatever is chosen under HD artwork, because they are the songs' own pictures and nothing made better, unless a pack has a jacket for the same song. In a window that is not wide they do not change how the menus are drawn, so there the sheets are seen, except where a pack is in use. The pictures are twice as large as the Switch's, because a graphics card that enlarges a picture a little blurs it. A folder without such covers works too.
- **Lettering:** the Switch has the artist in white letters without an edge. This game's sheets have dark ones with a white edge, and the folder is expected to have them like that.
- **Sound:** a song needs music and hit audio. The Switch has one file, so the hit audio of all new songs is one silent file: their sound begins with `ww_`, the music has the song's name, and the hit audio is `silence`.
- **Faces:** the places of the moving faces are a table by navigator in the original. `faces.txt` has them for the new ones, see packedFace().
- **Link Play:** a friend's avatar that is missing here is replaced by the first one, in `copy.cpp`. A song that somebody does not have cannot begin.
- **Together with custom songs:** those get numbers from 2000 on, behind everything else. When the card is stored, takeOwnOut() takes them out first, and then takePackOut() what belongs to this folder.

`test_switch_pack.py` makes a small folder from the game's own files, so it needs none of the Switch game. `hd_pack.py --switch` puts jackets, lettering, avatars, navigators and their heads for the new songs into a pack, if the artwork has them in `switch/pack`. Such a pack only fits to folders with the same sheets, which its marks name. With other sheets the lettering and the jackets of the pack are not used, and nothing else changes.

## Updates of the launcher

"Get updates" is in `port/launcher/updates.hpp`. Nothing is asked before the player presses it.

1. It asks GitHub for the latest release of the repository in `port/version.hpp`. A private repository answers "not found". Then `gh`, GitHub's own program, is asked, if the player has it and is signed in. The launcher never sees the sign-in.
2. The tag `pc-<number>` has to be higher than the number that is built into the launcher.
3. The ZIP is downloaded into memory. Its size and SHA-256 have to be those that GitHub tells. `archive.hpp` unpacks it and takes only plain names below the folder of the game.
4. The files go to `update-new` first. Then they take their places one by one, and the build before goes to `previous-build`. Windows lets a running program be moved, but not replaced, so `Play.exe` moves itself out of the way. It comes last, because the number of the build is in it.
5. If a file cannot be replaced, all go back. At the end the new launcher is started.

## How port and game meet

The game knows nothing of `port`. It calls its own functions, such as `OpenFile()` or `SwitchDown()`, and where those would reach the engine or the hardware, their bodies are in `port/flow`. `port/flow/prefix.h` stands in front of every decompiled file and turns a few calls of Windows, such as the clock, to functions of ours.

`song.hpp` in `decomp/tests` takes chart loader, judge and score without the rest of the program, inside the namespace `original`, so that a test can run whole songs in a moment.

`decomp/used.csv` lists every original function that `port` replaces, with the reason. @ref coverage "Documentation progress" lists all files.
