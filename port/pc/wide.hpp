/**
 * @file
 * One picture for the whole window, when that is wider than the game's screen.
 *
 * Off at first. The game goes on drawing its own 720 x 1280 pixels, and that picture is shown at the same place and in the
 * same size as always, pixel for pixel. What is beside it is drawn here, from the notes of `tape.hpp` and from what the
 * chart says, and never by asking the game to draw something twice. So a song knows nothing of it.
 *
 * `beside.hpp` draws what is beside a song.
 */
#pragma once
#include "../flow/flow.hpp"
namespace pc {
/** Whether the player wants it. */
bool wideOn();
/** Whether pictures are put together for the whole window: the player wants the wide picture, or friends are beside his song. */
bool wideWanted();
/** Switches it on or off, and keeps that. */
void setWide(bool on);
/** Size of the window's inside. For tests `wide.width` and `wide.height` take its place. */
SIZE wideWindow();
/** Whether there is a picture for the whole window now: it is wanted, and there is room beside the game. */
bool wideNow();
/**
 * Whether the menus are drawn at the window's size in a window that is not wide: with the pictures of `hd.hpp`, which could
 * not be seen on the game's 720 x 1280 pixels. They look as in the game. Never in a song.
 */
bool menusNow();
/** Whether the last picture was put together by composeWide(). */
bool wideShown();
/**
 * The game's place in a window: as large as fits, in the middle. The same as `fitted()` in `screen.cpp`.
 * @param size  Size of the window.
 */
RECT ownPlace(SIZE size);
/** Where it is now: ownPlace(), or another place of the same size while friends are beside it, see `link.hpp`. */
RECT widePlace(SIZE size);
/**
 * Puts the picture for the window together. Outside of `BeginScene()`. Changes the state of the device.
 * @param game  The game's picture, in any size.
 * @param from  The part of it that is shown.
 * @param part  How far it was moved on to the next frame, see play().
 * @return The picture, in the size of wideWindow(), or in that of the game's place for menusNow(). NULL when something has
 *         failed, or when there are no menus for menusNow().
 */
IDirect3DSurface9* composeWide(IDirect3DSurface9* game,const RECT& from,float part);
/** Frees everything that belongs to the device. */
void dropWide();
/** Saves the last picture for the window as a `.bmp` file. False without one. */
bool captureWide(const char* file);
/**
 * For tests: saves what the window shows of the game without the wide picture, in a window of the size of wideWindow().
 * @param game  The game's picture, in any size.
 * @param from  The part of it that is shown.
 * @param file  Path of the `.bmp` file.
 */
bool captureUsual(IDirect3DSurface9* game,const RECT& from,const char* file);
/** Writes to the log how long the pictures took. At the end of the program. */
void wideTotals();
}
