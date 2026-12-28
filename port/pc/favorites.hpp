/**
 * @file
 * Favorites. The arcade game has a tab for them, a mark for each song on the card, and even the name "Favorite". Only
 * the server could set the mark. Here the player does it in the song list.
 */
#pragma once
namespace pc {
/**
 * Whether the player can mark songs: only with a card, because the mark is kept there.
 * @return False for a guest.
 */
bool canMark();
/**
 * Whether a song is a favorite.
 * @param song  Song id.
 * @return False also for a guest.
 */
bool isFavorite(int song);
/**
 * Makes a song a favorite, or takes that back, and saves the card at once.
 * @param song  Song id.
 * @return Whether it is one now.
 */
bool toggleFavorite(int song);
/**
 * Whether favorites have changed outside of the song list, so that it has to look again.
 * @param now  They have changed just now. Otherwise the answer is given once.
 */
bool favoritesTouched(bool now=false);
/**
 * Whether the player gives the sign for it: both sticks together. Once for each time.
 *
 * Call it once a frame, after readSticks().
 */
bool favoriteSign();
/** Label for the hint in the song list: which signs mean something now. */
const char* listHint();

// ---- For tests
/**
 * Tells the test player what the song list shows. Once in every frame in which it takes orders.
 * @param tab    The tab, `SORT_GENRE` and so on.
 * @param row    Id of the focused row: a song, or a folder from `FIRST_FOLDER` on.
 * @param rows   Rows in the tab `SORT_MARKED`, folders included. 0 when it is not shown.
 */
void listShows(int tab,int row,int rows);
/**
 * The orders of the option `--list`: a letter for each push, given one after the other whenever the list is ready.
 *
 * `U` up, `D` down, `L` and `R` the tabs, `B` the button, `T` both sticks together, `.` waits half a second. After each one the log says what the
 * list shows.
 * @param letters  The letters.
 */
void setListOrders(const char* letters);
/**
 * What the test player presses for these orders.
 * @param[out] bits  The buttons, as for `flow::pressForTest()`.
 * @return False when there are no more orders.
 */
bool followListOrders(unsigned& bits);
}
