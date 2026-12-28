/**
 * @file
 * Free Play of the PC edition: any number of songs, no time limits in the menus, and the player decides when to stop.
 *
 * It is a card of its own on the screen "kind of game". The decompiled screens ask the functions below, always between
 * `#ifdef PC_EDITION` and `#endif`. Neither the matching build nor `gc471_arcade.exe` has any of it.
 */
#pragma once
namespace pc {
/** Whether the third card is Link Play instead of the options, see `cards.cpp`. */
bool linkCard();
/** Link Play was chosen: its page opens as soon as the song list is there, see `room.cpp`. */
void askLink();
/** Whether the card for Free Play could be added to the menu, see `cards.cpp`. Without it nobody can choose it. */
bool freePlayOffered();
/**
 * The player has chosen a kind of game.
 * @param free  True for Free Play.
 */
void chooseFreePlay(bool free);
/** Whether Free Play runs. From the choice until the player stops. */
bool freePlay();
/**
 * Sets up the count of songs, in the place of the operator's number.
 *
 * Two songs are always left, so that no screen ever thinks this is the last one.
 */
void beginFreePlay();
/** Counts a song that was played: the next one gets the next number, and two are still left. */
void nextFreeSong();
/**
 * Watches in the song list for the sign to stop: left stick to the left and right stick to the right, held for a
 * second. Call it once a frame, after readSticks().
 * @return True once, when the sign is complete. From then on freePlayStopped() is true.
 */
bool watchForStop();
/** Whether the player has just stopped, and the game has not yet reacted. */
bool freePlayStopped();
/** Ends Free Play: no songs are left, and time limits count again. */
void endFreePlay();
/**
 * How many songs at the beginning are left out on the reward screen, which has room for three.
 * @param songs  Songs of this game.
 * @return 0 outside of Free Play.
 */
int songsNotShown(int songs);
}
