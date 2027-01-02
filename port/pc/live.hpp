/**
 * @file
 * The game as the live picture of the editor for custom songs: `--live NAME`. It is a hidden copy as in `copy.hpp`, without card, sound and menus,
 * that goes straight into the only song of `GC_CUSTOM_DIR`. It shows the frame that the editor asks for (`jump.hpp`), and reads the chart again
 * when the editor has changed it. What both share is in `port/custom/live.hpp`.
 *
 * `--try LEVEL:MS` is the same way into the song, but in a window of its own, with sound and for a player: the editor's "Test play". It ends with the song, or by
 * Escape, and nothing of it is kept.
 */
#pragma once
#include <string>
namespace pc {
enum CopyTurn:int;
/** Opens the shared memory. False when it is not there. */
bool openLive(const std::wstring& name);
/** Makes this program a test play of a difficulty, 0 to 3, from a moment of the song on. */
void beTry(const std::wstring& what);
/** Whether it is one. */
bool trying();
/** What a pass of the main loop does then. */
CopyTurn tryTurn();
/** Follows the song. After the game's tasks. */
void tryFrame();
/** Whether the song is over. */
bool tryOver();
/** Whether this program is a live picture. */
bool living();
/** What a pass of the main loop does, for copyTurn(). */
CopyTurn liveTurn();
/** Passes over the pages before a song. For copyInput(). */
void liveInput();
/** Whether the editor is gone or does not want it any more. */
bool liveOver();
/** Gives the picture that was just drawn to the editor. At the end of a frame. */
void givePicture();
}
