/**
 * @file
 * The pages of a room, see `room.hpp`: the room with its players, the code to type, the wait before a song, and the results of all.
 */
#pragma once
#include <memory>
namespace Gdiplus { class Bitmap; }
namespace pc {
/** Whether the menu has Link Play: with `link.menu=1`, or in a build for testers, which has `link-play-alpha.txt` beside the EXE. In `link.cpp`. */
bool linkShown();
/** Opens the page of the room. */
void openRoom();
/** Opens the page to type a code. The page of the room follows. */
void openJoin();
/** Opens the page to type how friends on the internet reach this home, for a router that does not say it. */
void openAddress();
/** Opens the page that holds the game until everybody is there. Before the first frame of a song. */
void openBarrier();
/** Opens the results of the last match. */
void openMatchResult();
/** The icon of an avatar, 60 pixels wide and high. Empty when it cannot be read. In `link.cpp`. */
std::unique_ptr<Gdiplus::Bitmap> avatarIcon(int avatar);
/** Starts a second game without a window, whose test player joins the room, so that one can try all of this alone. In `link.cpp`. */
bool callTestFriend();
}
