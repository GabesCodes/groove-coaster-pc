/**
 * @file
 * Restarting a song and leaving it. The song itself knows nothing of this: it is freed and started again the way the
 * game does it, or its screen is closed.
 */
#pragma once
#include <memory>
namespace pc {
/** Whether a song runs in which the player may stop. Not in its last two seconds with BREAK: the result is made then. */
bool songRuns();
/** Opens the menu of a running song: go on, begin again, back to the song list. Nothing happens unless a song runs. */
void openSongMenu();
/** Begins the running song again, at once. Nothing happens unless a song runs. */
void restartSong();
/** The song that is loading begins without its page with the controls. */
void skipIntroduction();
/** Takes back what the running song has counted on the card so far, for practice. The rest is only counted at its end. */
void takeBackHits();
/** Goes back to the song list at once. The song counts for nothing. Nothing happens unless a song runs. */
void leaveSong();
/** Watches the songs: once a frame, after the game's tasks. */
void watchSong();
/** Whether the player has left the song that has just ended. True once. For `credit.cpp`. */
bool songLeft();
/**
 * An item is used up for the next song. For `difficulty.cpp`, before the game counts it.
 * @param item  Its id.
 */
void itemTaken(int item);
}
