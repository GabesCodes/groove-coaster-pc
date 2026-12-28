/**
 * @file
 * Where everybody stands in a match of Link Play, when friends are seen with their whole pictures. The player chooses a layout for two, for
 * three and for four players, and on which side he stands himself. Every picture keeps the shape of the game's own.
 */
#pragma once
#include "link.hpp"
namespace pc {
/** The layouts. */
enum Arrangement {
    ARRANGE_MIDDLE,                ///< The own picture in the middle, as large as alone, and friends at both sides. The usual one.
    ARRANGE_EVEN,                  ///< The same size for everybody, each in the middle of his share of the window.
    ARRANGE_LARGE,                 ///< The own picture as large as alone at one side, friends clearly smaller beside it.
    ARRANGE_COLUMN,                ///< The own picture in the middle, as large as alone, friends small below each other at one side.
    ARRANGEMENTS                   ///< Number of these.
};
/** The one that the player has chosen for so many players, 2 to 4. */
Arrangement arrangementFor(int players);
/** Whether he stands at the right. */
bool ownAtRight();
/**
 * Plans one. When friends would become too small to see anything, it is #ARRANGE_MIDDLE instead.
 * @param window   Size of the window.
 * @param friends  How many there are, 1 to 3.
 * @param how      The layout.
 * @param right    The player stands at the right. That is the same, seen in a mirror.
 * @return The places. No friends when there is no room for them.
 */
LinkLayout arrange(SIZE window,int friends,Arrangement how,bool right);
/** Opens the page to choose, with a picture of each layout in the shape of the window. */
void openArrangement();
}
