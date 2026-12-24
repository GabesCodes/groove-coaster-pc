/**
 * @file
 * The quick start: from the start of the program straight to the song list of Free Play, with the player's card.
 *
 * It goes through the same screens as a player. The test player presses the buttons, and the frames are not shown and do
 * not wait for the clock. So everything on the card happens as always. A screen with something to see, such as a reward,
 * runs as usual and leaves the buttons to the player.
 */
#pragma once
namespace pc {
/**
 * Prepares it, if the player has switched it on and there is a card.
 * @param always  True does not ask for the setting, for tests.
 */
void prepareQuickStart(bool always);
/** Whether frames are rushed now. Asked at the beginning of each. */
bool rushing();
/** What the test player presses, as for `flow::pressForTest()`. */
unsigned rushButtons();
/** A rushed frame is over: keeps it silent, and draws a page now and then. */
void rushed();
/** Ends it. The player takes over. */
void endQuickStart();
/** The song list takes orders. For `selectmusic.cpp`. */
void listReady();
}
