/**
 * @file
 * What the decompiled game needs around it in the arcade EXE: files, engine, screen, controls and the player's card.
 *
 * Every file of `port/flow` includes this. `main.cpp` calls these functions, one frame after the other. The game
 * itself knows none of them: it calls its own functions, such as `OpenFile()` or `SwitchDown()`, whose bodies in
 * `port/flow` use what is declared here.
 */
#pragma once
/**
 * Marks the files of `port/flow`. The headers they share with other programs, and the end of `prefix.h`, look at it.
 */
#define PORT_FLOW
#include "prefix.h"
#include <functional>
#include <memory>

#ifdef PC_EDITION
struct ButtonStates;
#endif
namespace flow {
// ---- Files (files.cpp). Names are the original's, "data/..."
/**
 * Reads a whole file. Works from any thread.
 *
 * Songs and models come first from the list of the 4.74 songs, if there is an update folder, everything else first from
 * the installed 4.71 data. See `locate()` in `files.cpp`.
 * @param name      The original's name, such as `data/system.cfg`, in Shift-JIS.
 * @param[out] out  The bytes. Not touched when it fails.
 * @return False when the file is missing or cannot be read. The log then says so.
 */
bool readFile(const char* name,std::vector<char>& out);
/**
 * Whether there is such a file. Does not open it.
 * @param name  The original's name, as for readFile().
 * @return False also for a file that spoilFiles() hides.
 */
bool hasFile(const char* name);
/**
 * Hands the files that were read since the last call to those who asked for them. Once a frame, before the tasks.
 *
 * Ends the game with fail() when a file is missing that a song cannot do without.
 * @param all  True waits first until everything that was asked for is read. For `--fast`, where frames run faster than
 *             the disk.
 */
void finishFiles(bool all);
/** Ends the reading thread at the end of the program. Files asked for later are never read. */
void closeFiles();
/** Whether a file is still waiting to be read or to be handed over. */
bool filesPending();
/**
 * For tests: makes files missing or damaged. Each call replaces what the last one said.
 * @param missing   Files whose names begin like this are not found. Empty for none.
 * @param nonsense  Files whose names begin like this consist of nine letters x. Empty for none.
 */
void spoilFiles(const std::string& missing,const std::string& nonsense);
/**
 * For tests: cuts off the end of files.
 * @param percent  How much of each file is left.
 * @param names    Files whose names begin like this are cut. Empty for none.
 */
void shortenFiles(int percent,const std::string& names);
/**
 * Ends the game with a message. The main loop does it in the current frame.
 *
 * For files that a song cannot do without: the original waits for them for ever or crashes. Tests use it too.
 * @param why  Text for the player and the log. Only the first call counts.
 */
void fail(const std::string& why);
/**
 * Whether the song waits in vain for its music. Counts frames, so it has to be called once a frame. In `views.cpp`.
 * @return True once, in the 300th frame of waiting in a row (5 seconds).
 */
bool musicStuck();

// ---- Engine (engine.cpp): the task list and the draw queue
/** Deletes the tasks that have ended and calls `Update()` of all others, lowest priority number first. */
void updateTasks();
/** Calls `Draw()` of all tasks, in the same order. */
void drawTasks();
/** Ends and deletes all tasks. At the end of the program. */
void endTasks();
/** Waits for the threads that the game has started, see startWorker(). */
void joinWorkers();
/**
 * Carries out this frame's drawing, smallest depth first, and empties the queue.
 *
 * What is queued meanwhile waits for the next frame.
 * @param screenStates  Called before each command, to set the device's usual states.
 */
void runQueue(void (*screenStates)());
/**
 * Moves a movie on by a frame and draws it. In `movies.cpp`.
 * @param command  The `MovieDraw` from the queue. Its movie is let go of again, see keepMovie().
 */
void drawMovie(const void* command);
/**
 * Holds on to a queued movie until it is drawn. In `movies.cpp`.
 * @param command  The `MovieDraw` that is being queued.
 */
void keepMovie(const void* command);
/** Forgets the movies and clips that nobody uses any more. Once a frame, after drawing. In `movies.cpp`. */
void moviesFrame();
/** Frees all movies and the movie player. In `movies.cpp`. */
void closeMovies();

// ---- Window and Direct3D (screen.cpp)
/**
 * Makes the window, the Direct3D device and the game's renderers, and sets the processor to calculate with 24 bits.
 * @param headless    True for tests without a display: a hidden window and a device that draws nothing.
 * @param fullscreen  True begins in full screen. Ignored when headless.
 * @return False when there is no window or device. The log says why for the device.
 */
bool openScreen(bool headless,bool fullscreen);
/** Frees renderers, device and window. */
void closeScreen();
/** Makes the shaders and buffers that the drawing code shares. Called by openScreen(). */
void createRenderers();
/** Sets the device's usual states: no depth test, alpha blending, texture times color, no shaders. */
void defaultStates();
/**
 * Draws a flat picture.
 * @param command  The `QuadCall` from the queue.
 */
void drawQuad(const void* command);
/**
 * Clears the picture and begins to draw. Brings a lost device back when that is possible.
 * @param color  Background, as a Direct3D color (ARGB).
 * @return False while there is no display to draw on. Then nothing may be drawn, and endFrame() is left out.
 */
bool beginFrame(unsigned color);
/** Ends the drawing and shows the picture, fitted into the window. */
void endFrame();
/** Lets go of what the device must not hold while it is reset. In `movies.cpp`. */
void lostScreen();
/**
 * Saves the last picture, 720x1280 pixels.
 * @param file  Path of the `.bmp` file.
 * @return False when the picture could not be read or the file not made.
 */
bool capture(const char* file);

// ---- Controls (controls.cpp)
/** Reads keyboard and controllers, and works out which buttons are pressed, released and repeated. Once a frame. */
void readControls();
/**
 * Sets the buttons for a test. From the first call on, the devices are not read any more.
 * @param bits  What is held, until the next call. Bit 0 to 4 are up, down, left, right and button of the left booster,
 *              5 to 9 those of the right one.
 */
void pressForTest(unsigned bits);
/**
 * What is held only by keys that write letters, for pages where the player types.
 * @return Bits as for pressForTest().
 */
unsigned typingBits();
/**
 * Whether a key of the keyboard belongs to a booster.
 * @param code  Its scan code, with 128 added for an extended key.
 * @return True if so. The keys can be chosen, see `controls.ini`.
 */
bool boosterKey(unsigned code);
#ifdef PC_EDITION
/** The buttons of this frame, for `port/pc/shortcuts.cpp`, which changes them in menus. Nothing else may: songs use what readControls() gives. */
ButtonStates& buttonStates();
/** Whether a test presses the buttons, see pressForTest(). */
bool testPresses();
#endif

// ---- The player's card, a file (saves.cpp)
/**
 * Says where the card is. Makes the folder and reads nothing.
 * @param folder  Folder of the profile. The card is `arcade.sav` in it.
 */
void openSaves(const wchar_t* folder);
/**
 * Moves the card reader on by a frame. It finds the card 90 frames after the game began to wait for it, or 600 frames
 * if the player has just put it away. In the PC edition it is there at once, apart from the second case.
 * @param startScreen  Whether the start screen is there. A card is only read then.
 */
void cardReaderFrame(bool startScreen);
#ifdef PC_EDITION
/** Whether the player has said no to his card on this start screen, so that he can begin as a guest now. */
bool cardPutAway();
#endif
/**
 * Which charts of a song can be played, by the files that are there.
 * @param song  Song id, 0 to `Avatars()->lastSong`.
 * @return 0 none, 1 all but Extra, 2 all of them. 2 also for a song without an Extra chart.
 */
int playableCharts(int song);
/** Finds out which songs have all their files. Ends the game with fail() if there is none. Once, while starting. */
void checkSongs();
/**
 * Whether the player has to be told that the card could not be written. True once, and again only after a write that
 * worked.
 */
bool saveProblem();
/** Full path of the card's file. */
const wchar_t* savePath();

/** Makes the game's `CTuneGameManager`. In `views.cpp`. */
void createTune();
/** Frees what the last song has loaded. In `views.cpp`. */
void closeTune();
/**
 * Whether a task is in the list. In `engine.cpp`.
 * @param name  The name it was started with, such as `CTitleTask`.
 * @return False also for one that has ended.
 */
bool hasTask(const char* name);

/** From here on a crash is written to the log, with the functions it came from. In `crash.cpp`. */
void watchCrashes();

extern IDirect3DDevice9* device;   ///< The Direct3D device. NULL before openScreen() and after closeScreen().
extern HWND window;                ///< The game's window.
extern bool noPicture;             ///< Without a display (`--headless`): everything runs, but nothing is drawn.
/**
 * Writes a line to the log `arcade.log`, with the number of the frame in front. Does nothing before the log is open.
 * @param format  As for `printf`, without the line end.
 */
void note(const char* format,...);
}
