/**
 * @file
 * The game's menus in another arrangement, for a window that is wider than its screen.
 *
 * The game runs its menus as always and draws them into its own picture. Here is noted what it draws and in which order:
 * the clips of the movies with their paths, and everything else by its draw calls (`tape.hpp`). paintMenus() draws the same
 * things once more, each at the place that `layout.hpp` gives it. So lists scroll, tabs change and pictures appear as in
 * the arcade's screens, from the same data at the same time.
 */
#pragma once
#include "../anim_movie.hpp"
#include "tape.hpp"
namespace pc {
/** Tells the name of a movie, the path of its `.rvb` file. */
void menuMovieNamed(const anim::Movie* movie,const char* name);
/** A movie is about to take its step and to be drawn. Gives the number that menuMovieDrawn() wants. */
int menuMovieBegins();
/**
 * Notes a movie that the game has just drawn.
 * @param movie  The movie, with the recording that was drawn.
 * @param first  From menuMovieBegins().
 */
void menuMovieDrawn(anim::Movie& movie,int first);
/** The game draws something of its own into a clip: true before, false after. */
void menuHook(bool begins);
/** The frame is complete. Call it right after endTape(). */
void menusDone();
/** The frame will not be shown: forgets its notes. In the place of menusDone(). */
void menusForget();
/** Whether the last frame shows menus that can be arranged. */
bool hasMenus();
/** Another number for each frame. */
int menuFrame();
/**
 * Draws the last frame arranged for a window, into the target that is set. Between `BeginScene()` and `EndScene()`.
 * @param window  Size of the target.
 * @return False when that is not possible. Then the target may have anything.
 */
bool paintMenus(SIZE window);
/** Writes to the log what was arranged, and what the game shows but the arrangement leaves out. At the end of the program. */
void menuTotals();
/** Frees what belongs to the device, before it is reset or freed. */
void dropMenus();
}
