/**
 * @file
 * Link Play: friends beside the player's own song. This is the running game's side.
 *
 * A friend's play is a stream of the switches that he presses (`plays.hpp`). For the split view a hidden copy of the game plays that
 * stream and hands over its pictures (`copy.hpp`, `handover.hpp`). For the rival view the points and the chain in the stream are enough,
 * and there is no copy.
 *
 * The player's own song is not touched, and nothing is drawn on his picture. It stays as large as it is without friends, unless he has
 * chosen a layout in which all are alike, see `arrange.hpp`. The running game never waits for a copy. Everything here is off at first.
 *
 * In a match (`room.hpp`) the streams arrive from the others while they play. Without a room, recorded plays of the same song can stand
 * in for friends, the newest first, and where there are none, the game's own demo player.
 */
#pragma once
#include "../flow/flow.hpp"
#include <vector>
namespace pc {
constexpr int kFriendsMost=3;      ///< A room has up to four players.
/** Where everybody is in a window. */
struct LinkLayout {
    RECT own{};                    ///< The player's own picture.
    std::vector<RECT> friends;     ///< The others, in their order. Empty when there is no room.
};
/**
 * Plans it, as the player wants it: see arrange(), or cards with points at the right of the own picture.
 * @param window   Size of the window.
 * @param friends  How many there are, 1 to 3.
 */
LinkLayout linkLayout(SIZE window,int friends);
/** Whether the player has switched Link Play on. */
bool linkOn();
/** Switches it on or off. */
void setLink(bool on);
/** How a friend is shown. */
enum LinkView {LINK_SPLIT,         ///< His whole picture.
    LINK_RIVAL                     ///< Name, points and chain.
};
/** The choice. */
LinkView linkView();
/** Opens the page with the choices. */
void openLink();
/** Opens the room if the player is in one, else openLink(). Nothing happens while Link Play is hidden, or in a match. */
void openLinkOrRoom();
/** The graphics card does not keep up in a match, although the picture is as simple as it gets: friends are shown as cards from now on. */
bool simplerFriends();
/** Once a frame, after the tasks: starts the copies, tells them which song it is, and how far it has gone. */
void linkFrame();
/** Whether friends are beside the song that runs now. Then the window's picture is put together as for the wide picture. */
bool linkShows();
/** Where the own picture is while linkShows(). */
RECT linkOwnPlace(SIZE window);
/**
 * Draws the friends. Outside of `BeginScene()`. Changes the state of the device.
 * @param to    The window's picture. The own picture is already in it.
 * @param size  Its size.
 */
void drawFriends(IDirect3DSurface9* to,SIZE size);
/** Lets go of everything that belongs to the device. */
void dropLink();
/** Ends the copies. */
void closeLink();
/** Writes to the log how it went. */
void linkTotals();
/** For tests: writes to the log where everybody would be in some windows. */
void testLayout();
}
