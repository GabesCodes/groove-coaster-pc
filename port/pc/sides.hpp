/**
 * @file
 * What is beside the picture when the window is wider than the game: the song with its art, the player's records, the
 * course that runs or the missions of the day.
 *
 * The game's picture is not touched. The sides are painted by Windows into the part of the window that would be black.
 * A thread of its own draws them, and only when something has changed. They stand still during a song.
 */
#pragma once
#include "../flow/flow.hpp"
namespace pc {
/** Whether the player wants them. */
bool sidesOn();
/** Switches them on or off, and keeps that. */
void showSides(bool on);
/** Looks whether they have to change, and has new ones painted. Once a frame, after the tasks. */
void watchSides();
/**
 * Paints them, for the message `WM_PAINT`.
 * @param window  The game's window.
 * @return False when there are none for its present size. Then nothing was painted.
 */
bool paintSides(HWND window);
/** Ends the thread. At the end of the program, before GDI+ ends. */
void closeSides();
}
