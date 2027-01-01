/**
 * @file
 * The way back from the screen for difficulty and items to the song list, for a song that was chosen by mistake.
 *
 * The arcade game has none: that screen only reads up, down, left, right and the buttons, and only the song follows it. Here the key for the
 * menu (Esc, Start) leads back at once. So does the sign that ends Free Play in the song list: both sticks apart, held for half a second, or
 * what the player has chosen in its place. An open shop window is closed first.
 *
 * The screen then ends the way it does for a course that is stopped: nothing is chosen, no item is used up and no stage is lost, and
 * `credit.cpp` goes on with the song list. A course and a match have their own ways out, in the menu.
 */
#pragma once
namespace pc {
/** Whether the player can go back now: he looks at the settings of a song that he has chosen himself, and has not confirmed them. */
bool canGoBack();
/** Goes back as soon as the screen can. For the key. @return False when that is not possible. */
bool askBack();
/** Reads the sticks for the screen. For `Choose()` in `difficulty.cpp`, once in each of its frames. */
void readSettings();
/**
 * Where the tab moves in this frame, in the place of `IsMenuPressed()`. A single stick waits four frames for the other one, as in the song list.
 * @return -1 to the left, 1 to the right, 0 for no move.
 */
int settingsTab();
/** Whether the player wants to go back. True once. Only asked when the screen takes orders. */
bool wantsBack();
/** Ends the screen without a song. Follows wantsBack(), unless that only closes a window. */
void goBack();
/** Whether the screen ends without a song, until the song list comes. */
bool goesBack();
/** The song list comes now. */
void backArrives();
/** Whether the song list is there because the player went back. Then it opens at that song, whatever the options say. */
bool cameBack();
/** Watches the screen. Once a frame, after the game's tasks. */
void watchBack();
/** Gives the guide at the bottom of the screen its fourth picture, if the player can go back with both sticks. After `ShowControls()`. */
void showBackGuide();
/** Label of the hint on the screen. */
const char* backHint();
}
