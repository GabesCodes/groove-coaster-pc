/**
 * @file
 * The game as a player of recorded plays: `--watch FILE` in a window of its own, or `--copy NAME` as a hidden copy that belongs to a
 * running game and hands its pictures to that, see `link.hpp`.
 *
 * Such a program goes from its start straight into a song, without title, card and menus. It never writes to a card. Its judge gets the
 * switches of the play, frame by frame, in the place of the player's.
 */
#pragma once
#include <string>
namespace pc {
/** Makes this program one, before anything else. `watch` is the file, or `copy` the name that the running game has given it. */
void beCopy(const std::wstring& watch,const std::wstring& copy);
/** The same for the live picture of the editor, see `live.hpp`. */
void beLive(const std::wstring& name);
/** The same for a test play from the editor. */
void beTrial(const std::wstring& what);
/** Whether this program is one. */
bool copying();
/** The name that the running game has given it. */
const std::wstring& copyName();
/** Whether it is hidden and silent. */
bool hiddenCopy();
/** What a pass of the main loop does. */
enum CopyTurn:int {COPY_FRAME,         ///< A frame of the game as usual.
    COPY_BLIND,                    ///< A frame that nobody sees, because it is behind. It is not drawn.
    COPY_SHOWN,                    ///< The song was set to a frame, which is only drawn. For `live.hpp`.
    COPY_WAIT                      ///< Nothing. There is no song, or its next frame is not due yet.
};
/** Decides that. Once the game has started. */
CopyTurn copyTurn();
/** Starts songs, and presses what the play says. After the game's tasks, before the switches are read and filed. */
void copyInput();
/** A frame is done. */
void copyFrameDone();
/** Whether it has to end: everything was watched, or the running game is gone. */
bool copyOver();
/** Writes to the log what it has done. */
void copyTotals();
}
