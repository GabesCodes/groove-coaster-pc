/**
 * @file
 * Finds a song among all of the list: by letters of its title or artist, by difficulty and level, and by what the
 * player has reached.
 */
#pragma once
#include <vector>
namespace pc {
/** Which charts the finder shows. */
enum Reached {
    REACHED_ALL,                   ///< All.
    REACHED_NOT_PLAYED,            ///< Never played.
    REACHED_NOT_CLEARED,           ///< Not cleared yet.
    REACHED_NO_CHAIN,              ///< Without a full chain.
    REACHED_FAVORITE,              ///< Favorites.
    REACHED_COUNT                  ///< Number of these.
};
/**
 * The song list is open and shows these songs. For `selectmusic.cpp`.
 * @param songs  Their ids.
 */
void listOpened(const std::vector<int>& songs);
/** The song list does not take a song any more. */
void listClosed();
/** Whether there is a list to find songs in. */
bool canFind();
/** Opens the finder. Nothing happens when there is no list. */
void openFinder();
/**
 * The song that the player has found, for the list to go there. Once.
 * @return Its id, or -1.
 */
int foundSong();
}
