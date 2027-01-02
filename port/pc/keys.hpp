/**
 * @file
 * Cards that earn their songs, as in the arcade.
 *
 * A new card of this edition owns everything. In Play.exe the player can have a card earn its songs instead (`card.earn` in `card.ini`).
 * Then the original's own rules decide what can be played, see `CNesysCommTask::ListSongs()`:
 * - A song whose SongData::price is below 0 is locked until the player has won it. 49 songs of the 4.71 list are.
 * - The Extra chart of a song needs rank S on its other three charts.
 * - Levels above 10 open one after the other: rank S on a chart opens the level above it.
 *
 * In the arcade the player won songs with keys, one for each game of three songs. The prices and the shop were on the server and are lost.
 * So the rule here is ours: every three finished songs give a key, and a key opens a song. Songs of courses and matches can be locked ones,
 * because everybody has the same there.
 *
 * Kept in `card.ini`: `card.earn` 1 for such a card, `card.keys`, `card.finished` songs since the last key, `card.open` the songs that keys
 * have opened. Switching #earnsSongs() off opens everything and forgets none of it.
 */
#pragma once
#include <string>
class CNesysCommTask;
namespace pc {
/** Whether the present player's card earns its songs. Never for a guest. */
bool earnsSongs();
/** Whether a song still waits for a key. */
bool songLocked(int song);
/**
 * Takes what custom songs have opened back from a card that earns its songs: the highest level counts only songs of the arcade, by the rule of
 * CNesysCommTask::ListSongs(), and all charts of a custom song are open.
 * @param session  The player's records, just after ListSongs() has worked out the rest.
 */
void earnWithoutOwn(CNesysCommTask& session);
/** Whether the present player can choose a chart in the song list: it is there, and it is open. */
bool chartOpen(int song,int difficulty);
/** Counts a finished song for the next key. */
void keyResult();
/** Whether there is a page with locked songs: for a card that earns them, in the song list. */
bool hasLockedSongs();
/** Opens the page, which is the song finder with these songs. Nothing happens without one. */
void openLockedSongs();
/** Whether the card has a key. */
bool hasKey();
/** Opens a song for a key. False when that is not possible. */
bool unlockSong(int song);
/** Closes all pages and plays a song that was just opened. */
void playOpened(int song);
/** "No keys", "1 key", "2 keys". */
std::wstring keysText();
/** The same, and how many songs there are to the next one. */
std::wstring keysNews();
/** Whether the song list closes for a song that was just opened. */
bool openedSongBegins();
/** Sets that song, in the place of the song list. False without one. */
bool nextOpenedSong();
}
