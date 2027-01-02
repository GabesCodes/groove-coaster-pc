/**
 * @file
 * Finds a song among all of the list: by letters of its title or artist, by difficulty and level, among the favorites, and by what the
 * player has reached. The same page gives a song to the queue of a room and a chart to a course, and shows the locked songs.
 */
#pragma once
#include <functional>
#include <string>
#include <vector>
namespace pc {
/** Which charts the finder shows. */
enum Reached {
    REACHED_ALL,                   ///< All.
    REACHED_NOT_PLAYED,            ///< Never played.
    REACHED_NOT_CLEARED,           ///< Not cleared yet.
    REACHED_NO_CHAIN               ///< Without a full chain.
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
/** Opens the same page with the songs that wait for a key, see `keys.hpp`. Nothing happens when there is no list. */
void openLockedFinder();
/**
 * Opens the same page to choose a chart among all that there are, also without a list. It begins with the favorites, if
 * there are any. In a room it goes on where the player has left it.
 * @param pick  Gets the song and the difficulty. Not called when the player goes back.
 * @param charts  Ask for a difficulty. Else it is -1.
 * @param own     Also songs that players have made.
 */
void openPicker(std::function<void(int song,int difficulty)> pick,bool charts=true,bool own=false);
/**
 * Keeps in `pc.ini` where the list was left. Only for a player with a card.
 * @param tab         The tab, a `SongSort`.
 * @param song        Song id.
 * @param difficulty  0 to 3.
 */
void rememberPlace(int tab,int song,int difficulty);
/**
 * Gives the place that was kept last, if there is one and the player wants to go there. Otherwise nothing changes.
 * @param[in,out] tab         The tab.
 * @param[in,out] song        Song id.
 * @param[in,out] difficulty  0 to 3.
 */
void lastPlace(unsigned short* tab,unsigned short* song,unsigned short* difficulty);
/**
 * Closes all pages and lets the open song list go to a song.
 * @param id          Song id.
 * @param difficulty  0 to 3, or -1 for the one that is chosen.
 * @return False when there is no list, or the song is not in it. Then nothing changes.
 */
bool goToSong(int id,int difficulty);
/** Changes a text of the game's files, which the game keeps in Shift-JIS. */
std::wstring gameText(const char* s);
/**
 * Makes texts comparable: small letters without accents and marks, no difference between wide and narrow or the two
 * kinds of kana, and no spaces.
 */
std::wstring plainText(const std::wstring& s);
/**
 * The song that the player has found, for the list to go there. Once.
 * @return Its id, or -1.
 */
int foundSong();
}
